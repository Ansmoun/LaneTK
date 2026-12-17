#include "lane/inotify.h"
#include "lane/log.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <unistd.h>

struct lane_inotify {
    lane_server *srv;
    int fd;
    int fd_handle;
    int wd;
    lane_inotify_cb cb;
    void *ud;
};

static void inotify_drain(lane_server *s, int fd, void *ud)
{
    lane_inotify *h = ud;
    (void)s;
    char buf[4096];
    for (;;) {
        ssize_t n = read(fd, buf, sizeof buf);
        if (n <= 0) break;
        ssize_t off = 0;
        while (off + (ssize_t)sizeof(struct inotify_event) <= n) {
            struct inotify_event *ev =
                (struct inotify_event *)(buf + off);
            const char *name = ev->len > 0 ? ev->name : NULL;
            if (h->cb) h->cb(name, h->ud);
            off += (ssize_t)(sizeof(struct inotify_event) + ev->len);
        }
    }
}

lane_inotify *lane_inotify_watch(lane_server *s, const char *path,
                                 unsigned mask, lane_inotify_cb cb, void *ud)
{
    if (!s || !path || !*path || !cb) return NULL;
    int fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (fd < 0) return NULL;
    if (mask == 0) mask = LANE_IN_MODIFY | LANE_IN_CLOSE_WRITE;
    int wd = inotify_add_watch(fd, path, mask);
    if (wd < 0) {
        close(fd);
        return NULL;
    }
    lane_inotify *h = calloc(1, sizeof *h);
    if (!h) {
        inotify_rm_watch(fd, wd);
        close(fd);
        return NULL;
    }
    h->srv = s;
    h->fd = fd;
    h->wd = wd;
    h->cb = cb;
    h->ud = ud;
    h->fd_handle = lane_server_add_fd(s, fd, inotify_drain, h);
    LANE_LOGI("inotify", "observando %s (fd=%d, wd=%d)", path, fd, wd);
    return h;
}

void lane_inotify_close(lane_inotify *h)
{
    if (!h) return;
    if (h->fd >= 0) {
        inotify_rm_watch(h->fd, h->wd);
        /* dar de baja el fd del server ANTES de cerrarlo */
        lane_server_del_fd(h->srv, h->fd_handle);
        close(h->fd);
        h->fd = -1;
    }
    free(h);
}

int lane_inotify_fd(const lane_inotify *h)
{
    return h ? h->fd : -1;
}
