#include "lane/reload.h"
#include "lane/log.h"

#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <unistd.h>

#define LANE_RELOAD_MAX_CBS 32

typedef struct {
    void (*cb)(void *ud);
    void *ud;
} lane_reload_cb_entry;

static lane_reload_cb_entry reload_cbs[LANE_RELOAD_MAX_CBS];
static int reload_n_cbs;
static int reload_fd = -1;

static void reload_dispatch(lane_server *s, int fd, void *ud)
{
    (void)s;
    (void)ud;
    struct signalfd_siginfo info;
    while (read(fd, &info, sizeof info) == (ssize_t)sizeof info) {
        LANE_LOGI("reload", "SIGUSR1 recibida (pid emisor=%u)",
                  (unsigned)info.ssi_pid);
    }
    for (int i = 0; i < reload_n_cbs; i++) {
        if (reload_cbs[i].cb) reload_cbs[i].cb(reload_cbs[i].ud);
    }
}

int lane_reload_install(lane_server *s, void (*cb)(void *ud), void *ud)
{
    if (!s || !cb) return -1;
    if (reload_n_cbs >= LANE_RELOAD_MAX_CBS) {
        LANE_LOGE("reload", "sin slots de callback (max %d)",
                  LANE_RELOAD_MAX_CBS);
        return -1;
    }
    reload_cbs[reload_n_cbs].cb = cb;
    reload_cbs[reload_n_cbs].ud = ud;
    reload_n_cbs++;
    if (reload_fd >= 0) return reload_fd;

    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    if (sigprocmask(SIG_BLOCK, &set, NULL) != 0) {
        LANE_LOGE("reload", "sigprocmask fallo");
        reload_n_cbs--;
        return -1;
    }
    int fd = signalfd(-1, &set, SFD_NONBLOCK | SFD_CLOEXEC);
    if (fd < 0) {
        LANE_LOGE("reload", "signalfd fallo");
        reload_n_cbs--;
        return -1;
    }
    if (lane_server_add_fd(s, fd, reload_dispatch, NULL) < 0) {
        LANE_LOGE("reload", "no se pudo registrar el signalfd en el server");
        close(fd);
        reload_n_cbs--;
        return -1;
    }
    reload_fd = fd;
    LANE_LOGI("reload", "signalfd creado (fd=%d)", fd);
    return fd;
}

int lane_reload_cmdline_matches(const char *cmdline, size_t len)
{
    if (!cmdline || len == 0) return 0;
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i < len && cmdline[i] != '\0') continue;
        size_t seg_len = i - start;
        if (seg_len > 0) {
            const char *seg = cmdline + start;
            const char *apps = memmem(seg, seg_len, "apps/", 5);
            if (apps && memmem(apps, seg_len - (size_t)(apps - seg),
                               ".lua", 4)) {
                return 1;
            }
        }
        start = i + 1;
    }
    return 0;
}

int lane_reload_broadcast(void)
{
    pid_t self = getpid();
    int n = 0;
    DIR *d = opendir("/proc");
    if (!d) {
        LANE_LOGE("reload", "no se pudo abrir /proc");
        return 0;
    }
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        char *end = NULL;
        long pid = strtol(de->d_name, &end, 10);
        if (!end || *end != '\0' || pid < 1) continue;
        if ((pid_t)pid == self) continue;
        char path[64];
        snprintf(path, sizeof path, "/proc/%ld/cmdline", pid);
        char buf[4096];
        int fd = open(path, O_RDONLY);
        if (fd < 0) continue;
        ssize_t rn = read(fd, buf, sizeof buf);
        close(fd);
        if (rn <= 0) continue;
        if (!lane_reload_cmdline_matches(buf, (size_t)rn)) continue;
        if (kill((pid_t)pid, SIGUSR1) == 0) n++;
    }
    closedir(d);
    LANE_LOGI("reload", "broadcast SIGUSR1 a %d procesos", n);
    return n;
}
