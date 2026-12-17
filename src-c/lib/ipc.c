#include "lane/ipc.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

int lane_ipc_listen(const char *path)
{
    struct sockaddr_un sa;
    if (strlen(path) >= sizeof sa.sun_path) {
        errno = ENAMETOOLONG;
        return -1;
    }

    int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;

    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    strncpy(sa.sun_path, path, sizeof sa.sun_path - 1);

    unlink(path);
    if (bind(fd, (struct sockaddr *)&sa, sizeof sa) < 0) goto fail;
    if (chmod(path, 0600) < 0) goto fail;
    if (listen(fd, 16) < 0) goto fail;
    return fd;

fail:
    {
        int e = errno;
        close(fd);
        errno = e;
    }
    return -1;
}

int lane_ipc_accept(int server_fd)
{
    for (;;) {
        int fd = accept4(server_fd, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK);
        if (fd >= 0) return fd;
        if (errno == EINTR) continue;
        return -1;
    }
}

int lane_ipc_connect(const char *path, int timeout_ms)
{
    struct sockaddr_un sa;
    if (strlen(path) >= sizeof sa.sun_path) {
        errno = ENAMETOOLONG;
        return -1;
    }

    int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0) return -1;

    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    strncpy(sa.sun_path, path, sizeof sa.sun_path - 1);

    if (connect(fd, (struct sockaddr *)&sa, sizeof sa) < 0) {
        if (errno != EINPROGRESS) goto fail;
        struct pollfd pf = { .fd = fd, .events = POLLOUT, .revents = 0 };
        int pr;
        for (;;) {
            pr = poll(&pf, 1, timeout_ms);
            if (pr >= 0 || errno != EINTR) break;
        }
        if (pr != 1) goto fail;
        int err = 0;
        socklen_t elen = sizeof err;
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &elen) < 0 || err != 0) {
            if (err) errno = err;
            goto fail;
        }
    }
    return fd;

fail:
    {
        int e = errno;
        close(fd);
        errno = e;
    }
    return -1;
}

int lane_ipc_send(int fd, const void *buf, size_t n, int timeout_ms)
{
    if (n > LANE_IPC_MAX) {
        errno = EMSGSIZE;
        return -1;
    }
    long long deadline = -1;
    if (timeout_ms >= 0) {
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        deadline = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000 + timeout_ms;
    }
    const unsigned char *p = buf;
    size_t left = n;
    while (left) {
        ssize_t w = send(fd, p, left, MSG_NOSIGNAL);
        if (w >= 0) {
            p += w;
            left -= (size_t)w;
            continue;
        }
        if (errno == EINTR) continue;
        if (errno != EAGAIN && errno != EWOULDBLOCK) return -1;

        long long wait = timeout_ms;
        if (deadline >= 0) {
            struct timespec ts;
            clock_gettime(CLOCK_MONOTONIC, &ts);
            long long now = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
            wait = deadline - now;
            if (wait <= 0) {
                errno = ETIMEDOUT;
                return -1;
            }
        }
        struct pollfd pf = { .fd = fd, .events = POLLOUT, .revents = 0 };
        int pr = poll(&pf, 1, (int)wait);
        if (pr < 0 && errno != EINTR) return -1;
        if (pr == 0) {
            errno = ETIMEDOUT;
            return -1;
        }
    }
    return 0;
}

int lane_ipc_recv(int fd, void *buf, size_t cap, size_t *out_n, int timeout_ms)
{
    long long deadline = -1;
    if (timeout_ms >= 0) {
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        deadline = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000 + timeout_ms;
    }
    for (;;) {
        ssize_t r = recv(fd, buf, cap, 0);
        if (r >= 0) {
            if (out_n) *out_n = (size_t)r;
            return 0;
        }
        if (errno == EINTR) continue;
        if (errno != EAGAIN && errno != EWOULDBLOCK) return -1;

        long long wait = timeout_ms;
        if (deadline >= 0) {
            struct timespec ts;
            clock_gettime(CLOCK_MONOTONIC, &ts);
            long long now = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
            wait = deadline - now;
            if (wait <= 0) {
                errno = ETIMEDOUT;
                return -1;
            }
        }
        struct pollfd pf = { .fd = fd, .events = POLLIN, .revents = 0 };
        int pr = poll(&pf, 1, (int)wait);
        if (pr < 0 && errno != EINTR) return -1;
        if (pr == 0) {
            errno = ETIMEDOUT;
            return -1;
        }
    }
}

void lane_ipc_close(int fd)
{
    if (fd >= 0) close(fd);
}
