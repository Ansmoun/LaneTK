#include "lane/async.h"
#include "lane/fdutil.h"
#include "lane/log.h"
#include "lane/strbuf.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define ASYNC_MAX_OUT (1024 * 1024)

struct lane_async {
    lane_server *srv;
    pid_t pid;
    int pipe_fd;
    int fd_handle;
    int timer_id;
    int killed;
    int done;
    lane_async_cb cb;
    void *ud;
    lane_strbuf out;
};

/* Mata al grupo del hijo: el comando puede haber creado nietos (p. ej.
 * `sh -c "sleep 5"` donde sh no hace exec) que heredan el pipe y lo
 * mantienen abierto; matar solo al pid directo los deja sujetos a él. */
static void kill_proc_group(pid_t pid, int sig)
{
    if (kill(-pid, sig) != 0 && errno == ESRCH) kill(pid, sig);
}

/* Recoge al hijo: exit code por waitpid. 0 = vivo, 1 = terminado
 * (code en *code_out), -1 = error. */
static int reap(lane_async *a, int *code_out)
{
    int st = 0;
    pid_t r = waitpid(a->pid, &st, WNOHANG);
    if (r == 0) return 0;
    if (r < 0) {
        *code_out = -1;
        return 1;
    }
    if (WIFEXITED(st)) *code_out = WEXITSTATUS(st);
    else if (WIFSIGNALED(st)) *code_out = 128 + WTERMSIG(st);
    else *code_out = -1;
    return 1;
}

static void finish(lane_async *a, int code)
{
    if (a->done) return;
    a->done = 1;
    if (a->fd_handle >= 0) {
        lane_server_del_fd(a->srv, a->fd_handle);
        a->fd_handle = -1;
    }
    if (a->timer_id) {
        lane_server_del_timer(a->srv, a->timer_id);
        a->timer_id = 0;
    }
    if (a->pipe_fd >= 0) {
        close(a->pipe_fd);
        a->pipe_fd = -1;
    }
    if (a->cb) a->cb(code, lane_sb_cstr(&a->out), a->ud);
    lane_sb_free(&a->out);
    free(a);
}

static void async_fd_cb(lane_server *s, int fd, void *ud)
{
    (void)s;
    lane_async *a = ud;
    char buf[4096];
    ssize_t n;
    while ((n = read(fd, buf, sizeof buf)) > 0) {
        if (a->out.len < ASYNC_MAX_OUT) lane_sb_add(&a->out, buf, (size_t)n);
    }
    if (n == 0) {
        int code = -1;
        for (int i = 0; i < 50; i++) {
            if (reap(a, &code)) break;
            usleep(1000);
        }
        finish(a, a->killed ? -1 : code);
    }
}

static void async_timeout_cb(lane_server *s, void *ud)
{
    (void)s;
    lane_async *a = ud;
    a->timer_id = 0;
    if (a->done) return;
    if (!a->killed) {
        a->killed = 1;
        kill_proc_group(a->pid, SIGTERM);
        LANE_LOGW("async", "timeout: SIGTERM al hijo (pid=%d)", (int)a->pid);
        a->timer_id = lane_server_add_timer(s, 500, 1, async_timeout_cb, a);
        return;
    }
    kill_proc_group(a->pid, SIGKILL);
}

lane_async *lane_async_run(lane_server *s, const char *cmd, int timeout_ms,
                           lane_async_cb cb, void *ud)
{
    if (!s || !cb) return NULL;
    if (!cmd || !*cmd) {
        cb(-1, "", ud);
        return NULL;
    }
    lane_async *a = calloc(1, sizeof *a);
    if (!a) {
        cb(-1, "", ud);
        return NULL;
    }
    a->srv = s;
    a->cb = cb;
    a->ud = ud;
    a->pipe_fd = -1;
    a->fd_handle = -1;
    lane_sb_init(&a->out);

    int fds[2];
    if (pipe(fds) != 0) {
        lane_sb_free(&a->out);
        free(a);
        cb(-1, "", ud);
        return NULL;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        lane_sb_free(&a->out);
        free(a);
        cb(-1, "", ud);
        return NULL;
    }
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            if (devnull > 2) close(devnull);
        }
        dup2(fds[1], STDOUT_FILENO);
        dup2(fds[1], STDERR_FILENO);
        close(fds[0]);
        close(fds[1]);
        setpgid(0, 0);
        char *const argv[] = { (char *)"sh", (char *)"-c", (char *)cmd,
                               NULL };
        execv("/bin/sh", argv);
        _exit(127);
    }
    close(fds[1]);
    a->pid = pid;
    a->pipe_fd = fds[0];
    lane_fd_cloexec(fds[0]);
    lane_fd_nonblock(fds[0], 1);
    a->fd_handle = lane_server_add_fd(s, fds[0], async_fd_cb, a);
    if (a->fd_handle < 0) {
        kill_proc_group(pid, SIGKILL);
        close(fds[0]);
        lane_sb_free(&a->out);
        free(a);
        cb(-1, "", ud);
        return NULL;
    }
    if (timeout_ms > 0)
        a->timer_id = lane_server_add_timer(s, timeout_ms, 1,
                                            async_timeout_cb, a);
    return a;
}

void lane_async_cancel(lane_async *a)
{
    if (!a || a->done) return;
    kill_proc_group(a->pid, SIGKILL);
    a->killed = 1;
    finish(a, -1);
}
