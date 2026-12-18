#include "lane/usock.h"
#include "lane/fdutil.h"
#include "lane/log.h"

#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define LANE_USOCK_MAX_LINE 4096

struct lane_usock {
    int fd;
    char path[108];
    lane_usock_handler handler;
    void *ud;
    int registered;
    lane_server *srv;
};

static int usock_bind_listen(int fd, const char *path)
{
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    if (strlen(path) >= sizeof addr.sun_path) {
        LANE_LOGE("usock", "path demasiado largo (%s)", path);
        return -1;
    }
    snprintf(addr.sun_path, sizeof addr.sun_path, "%s", path);
    if (bind(fd, (struct sockaddr *)&addr, sizeof addr) < 0) return -1;
    if (listen(fd, 8) < 0) return -1;
    return 0;
}

/* Atiende UNA linea de un cliente ya aceptado: bloquea hasta la
 * linea (el fd del cliente es bloqueante), responde y cierra. */
static void usock_serve_client(int cfd, lane_usock_handler handler, void *ud)
{
    char buf[LANE_USOCK_MAX_LINE];
    ssize_t n = read(cfd, buf, sizeof buf - 1);
    if (n > 0) {
        buf[n] = '\0';
        char *nl = memchr(buf, '\n', (size_t)n);
        if (nl) *nl = '\0';
        const char *args = "";
        char *sp = strchr(buf, ' ');
        if (sp) {
            *sp = '\0';
            args = sp + 1;
        }
        char errbuf[192];
        errbuf[0] = '\0';
        const char *reply = handler(buf, args, ud, errbuf, sizeof errbuf);
        char out[LANE_USOCK_MAX_LINE + 8];
        if (reply) {
            snprintf(out, sizeof out, "%s\n", reply);
        } else {
            snprintf(out, sizeof out, "error: %s\n",
                     errbuf[0] ? errbuf : "sin respuesta");
        }
        size_t out_len = strlen(out);
        ssize_t wn = send(cfd, out, out_len, MSG_NOSIGNAL);
        (void)wn;
    }
    close(cfd);
}

void lane_usock_dispatch(lane_usock *u)
{
    if (!u || u->fd < 0) return;
    for (;;) {
        int cfd = accept(u->fd, NULL, NULL);
        if (cfd < 0) return;
        lane_fd_nonblock(cfd, 0);
        usock_serve_client(cfd, u->handler, u->ud);
    }
}

static void usock_loop_cb(lane_server *s, int fd, void *ud)
{
    (void)s;
    (void)fd;
    lane_usock_dispatch((lane_usock *)ud);
}

static lane_usock *usock_new(const char *path, lane_usock_handler handler,
                             void *ud)
{
    if (!path || !handler) return NULL;
    unlink(path);
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        LANE_LOGE("usock", "socket() fallo (errno=%d)", errno);
        return NULL;
    }
    if (usock_bind_listen(fd, path) < 0) {
        LANE_LOGE("usock", "bind/listen fallo en %s (errno=%d)", path, errno);
        close(fd);
        unlink(path);
        return NULL;
    }
    lane_usock *u = calloc(1, sizeof *u);
    if (!u) {
        close(fd);
        unlink(path);
        return NULL;
    }
    u->fd = fd;
    snprintf(u->path, sizeof u->path, "%s", path);
    u->handler = handler;
    u->ud = ud;
    return u;
}

lane_usock *lane_usock_server(lane_server *s, const char *path,
                              lane_usock_handler handler, void *ud)
{
    lane_usock *u = usock_new(path, handler, ud);
    if (!u) return NULL;
    u->srv = s;
    if (lane_server_add_fd(s, u->fd, usock_loop_cb, u) < 0) {
        LANE_LOGE("usock", "no se pudo registrar en el server");
        lane_usock_close(u);
        return NULL;
    }
    u->registered = 1;
    LANE_LOGI("usock", "escuchando en %s (fd=%d)", path, u->fd);
    return u;
}

lane_usock *lane_usock_server_manual(const char *path,
                                     lane_usock_handler handler, void *ud)
{
    lane_usock *u = usock_new(path, handler, ud);
    if (u) LANE_LOGI("usock", "escuchando en %s (manual, fd=%d)", path, u->fd);
    return u;
}

int lane_usock_fd(const lane_usock *u)
{
    return u ? u->fd : -1;
}

void lane_usock_close(lane_usock *u)
{
    if (!u) return;
    if (u->registered && u->srv) lane_server_del_fd(u->srv, u->fd);
    if (u->fd >= 0) close(u->fd);
    if (u->path[0]) unlink(u->path);
    free(u);
}

char *lane_usock_client(const char *path, const char *cmd, int timeout_ms,
                        char *err, size_t errsz)
{
    if (err && errsz) err[0] = '\0';
    if (!path || !cmd) {
        if (err) snprintf(err, errsz, "falta path o cmd");
        return NULL;
    }
    if (strlen(path) >= 108) {
        if (err) snprintf(err, errsz, "path demasiado largo");
        return NULL;
    }
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        if (err) snprintf(err, errsz, "socket() fallo (errno=%d)", errno);
        return NULL;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path, "%s", path);

    int rc = connect(fd, (struct sockaddr *)&addr, sizeof addr);
    if (rc < 0 && errno == EINPROGRESS) {
        int to = timeout_ms > 0 ? timeout_ms : 5000;
        struct pollfd pfd = { .fd = fd, .events = POLLOUT, .revents = 0 };
        rc = poll(&pfd, 1, to) > 0 ? 0 : -1;
        if (rc == 0) {
            int soerr = 0;
            socklen_t slen = sizeof soerr;
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &soerr, &slen) == 0 &&
                soerr != 0) {
                errno = soerr;
                rc = -1;
            }
        }
    }
    if (rc < 0) {
        if (err) snprintf(err, errsz, "connect fallo (errno=%d)", errno);
        close(fd);
        return NULL;
    }

    int to = timeout_ms > 0 ? timeout_ms : 5;
    struct timeval tv = { .tv_sec = to, .tv_usec = 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    lane_fd_nonblock(fd, 0);

    char msg[LANE_USOCK_MAX_LINE];
    snprintf(msg, sizeof msg, "%s\n", cmd);
    if (lane_write_all(fd, msg, strlen(msg)) < 0) {
        if (err) snprintf(err, errsz, "write fallo (errno=%d)", errno);
        close(fd);
        return NULL;
    }

    char buf[LANE_USOCK_MAX_LINE];
    ssize_t n = read(fd, buf, sizeof buf - 1);
    close(fd);
    if (n <= 0) {
        if (err) snprintf(err, errsz, "sin respuesta");
        return NULL;
    }
    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' ||
                     buf[n - 1] == ' ')) {
        buf[--n] = '\0';
    }
    char *reply = strdup(buf);
    if (!reply && err) snprintf(err, errsz, "sin memoria");
    return reply;
}
