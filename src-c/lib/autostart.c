#include "lane/autostart.h"
#include "lane/log.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <xcb/xcb.h>
#include <unistd.h>

int lane_autostart_wait_x(const char *disp, int timeout_ms)
{
    long remaining = timeout_ms > 0 ? timeout_ms : 10000;
    for (;;) {
        xcb_connection_t *c = xcb_connect(disp, NULL);
        int err = (!c || xcb_connection_has_error(c));
        if (c) xcb_disconnect(c);
        if (!err) return 1;
        if (remaining <= 0) return 0;
        long step = remaining < 200 ? remaining : 200;
        struct timespec ts = { .tv_sec = 0, .tv_nsec = step * 1000000L };
        nanosleep(&ts, NULL);
        remaining -= step;
    }
}

static void spawn_daemon(const char *name, const char *cmd)
{
    char logpath[128];
    snprintf(logpath, sizeof logpath, "/tmp/lanetk-%.64s.log",
             name ? name : "daemon");
    pid_t pid = fork();
    if (pid < 0) {
        LANE_LOGE("autostart", "%s: fork fallo (errno=%d)", name, errno);
        return;
    }
    if (pid == 0) {
        setsid();
        signal(SIGHUP, SIG_IGN);
        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            if (devnull > STDERR_FILENO) close(devnull);
        }
        int logfd = open(logpath, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (logfd >= 0) {
            dup2(logfd, STDOUT_FILENO);
            dup2(logfd, STDERR_FILENO);
            if (logfd > STDERR_FILENO) close(logfd);
        }
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    LANE_LOGI("autostart", "%s lanzado (pid=%d, log=%s)", name, (int)pid,
              logpath);
}

int lane_autostart_run(const lane_autostart_entry *entries, int n)
{
    if (!entries || n <= 0) return 0;
    int launched = 0;
    for (int i = 0; i < n; i++) {
        const lane_autostart_entry *e = &entries[i];
        if (!e->cmd || !*e->cmd) continue;
        if (e->wait_x) {
            if (!lane_autostart_wait_x(NULL, 10000)) {
                LANE_LOGE("autostart", "%s: timeout esperando X",
                          e->name ? e->name : "?");
                continue;
            }
        }
        if (e->delay_ms > 0) {
            struct timespec ts = { .tv_sec = e->delay_ms / 1000,
                                   .tv_nsec = (e->delay_ms % 1000) * 1000000L };
            nanosleep(&ts, NULL);
        }
        spawn_daemon(e->name, e->cmd);
        launched++;
    }
    return launched;
}
