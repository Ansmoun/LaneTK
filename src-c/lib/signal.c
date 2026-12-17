#include "lane/signal.h"
#include "lane/log.h"

#include <signal.h>
#include <stdio.h>
#include <sys/signalfd.h>
#include <unistd.h>

typedef struct {
    void (*cb)(void *ud);
    void *ud;
} lane_signal_trampoline;

static void lane_signal_dispatch(lane_server *s, int fd, void *ud)
{
    (void)s;
    (void)fd;
    lane_signal_trampoline *t = ud;
    struct signalfd_siginfo info;
    while (read(fd, &info, sizeof info) == (ssize_t)sizeof info) {
        LANE_LOGI("signal", "senal recibida (signo=%u)", info.ssi_signo);
    }
    if (t && t->cb) t->cb(t->ud);
}

int lane_signal_watch(lane_server *s, int signum, void (*cb)(void *ud),
                      void *ud)
{
    if (!s || !cb || signum <= 0) return -1;
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, signum);
    if (sigprocmask(SIG_BLOCK, &set, NULL) != 0) {
        LANE_LOGE("signal", "sigprocmask fallo (signum=%d)", signum);
        return -1;
    }
    int fd = signalfd(-1, &set, SFD_NONBLOCK | SFD_CLOEXEC);
    if (fd < 0) {
        LANE_LOGE("signal", "signalfd fallo (signum=%d)", signum);
        return -1;
    }
    LANE_LOGI("signal", "signalfd creado (signum=%d, fd=%d)", signum, fd);
    static lane_signal_trampoline trampolines[16];
    static int n_trampolines;
    if (n_trampolines >= 16) {
        LANE_LOGE("signal", "sin slots de trampoline (max 16)");
        close(fd);
        return -1;
    }
    lane_signal_trampoline *t = &trampolines[n_trampolines++];
    t->cb = cb;
    t->ud = ud;
    lane_server_add_fd(s, fd, lane_signal_dispatch, t);
    return fd;
}

int lane_signal_send(int pid, int signum)
{
    if (pid < 1) return 0;
    return kill((pid_t)pid, signum) == 0;
}

int lane_signal_self_pid(void)
{
    return (int)getpid();
}
