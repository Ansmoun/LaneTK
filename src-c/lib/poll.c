#include "lane/poll.h"

#include <poll.h>

int lane_poll_wait_readable(int fd, int timeout_ms, int *broken)
{
    if (broken) *broken = 0;
    struct pollfd pfd = { .fd = fd, .events = POLLIN, .revents = 0 };
    int n = poll(&pfd, 1, timeout_ms);
    if (n < 0) return -1;
    int brk = (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) != 0;
    if (broken) *broken = brk;
    return n > 0;
}

int lane_poll_wait_multi(const int *fds, int n, int timeout_ms,
                         lane_poll_fdres *res, int *any_readable,
                         int *first_broken)
{
    if (any_readable) *any_readable = 0;
    if (first_broken) *first_broken = 0;
    if (n <= 0 || !fds || !res) return n <= 0 ? 0 : -1;

    struct pollfd pfds[64];
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) {
        pfds[i].fd = fds[i];
        pfds[i].events = POLLIN;
        pfds[i].revents = 0;
        res[i].ready = 0;
        res[i].broken = 0;
    }

    int ret = poll(pfds, (nfds_t)n, timeout_ms);
    if (ret < 0) return -1;

    int any = 0;
    for (int i = 0; i < n; i++) {
        if (pfds[i].revents == 0) continue;
        res[i].ready = 1;
        any = 1;
        if (pfds[i].revents & (POLLHUP | POLLERR | POLLNVAL)) {
            res[i].broken = 1;
            if (i == 0 && first_broken) *first_broken = 1;
        }
    }
    if (any_readable) *any_readable = any;
    return 0;
}
