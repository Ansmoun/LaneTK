#include "lane/loop.h"

#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct lane_fdentry {
    int fd;
    int events;
    lane_loop_fd_cb cb;
    void *ud;
    int alive;
};

struct lane_timer {
    int id;
    int repeat;
    long long timeout_ms;
    long long deadline_ms;
    lane_loop_timer_cb cb;
    void *ud;
    int alive;
};

struct lane_loop {
    struct lane_fdentry *fds;
    size_t nfd, capfd;
    struct lane_timer *timers;
    size_t ntm, captm;
    int next_timer_id;
    int quit;
    struct pollfd *scratch;
    size_t capscratch;
};

static long long lane_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

long long lane_loop_now_ms(void)
{
    return lane_now_ms();
}

lane_loop *lane_loop_new(void)
{
    lane_loop *l = calloc(1, sizeof *l);
    if (!l) return NULL;
    l->next_timer_id = 1;
    return l;
}

void lane_loop_free(lane_loop *l)
{
    if (!l) return;
    free(l->fds);
    free(l->timers);
    free(l->scratch);
    free(l);
}

static struct lane_fdentry *lane_loop_find_fd(lane_loop *l, int fd)
{
    for (size_t i = 0; i < l->nfd; i++)
        if (l->fds[i].alive && l->fds[i].fd == fd) return &l->fds[i];
    return NULL;
}

int lane_loop_add_fd(lane_loop *l, int fd, int events, lane_loop_fd_cb cb, void *ud)
{
    if (lane_loop_find_fd(l, fd)) return -1;
    if (l->nfd == l->capfd) {
        size_t cap = l->capfd ? l->capfd * 2 : 8;
        struct lane_fdentry *nf = realloc(l->fds, cap * sizeof *nf);
        if (!nf) return -1;
        l->fds = nf;
        l->capfd = cap;
    }
    struct lane_fdentry *e = &l->fds[l->nfd++];
    e->fd = fd;
    e->events = events;
    e->cb = cb;
    e->ud = ud;
    e->alive = 1;
    return 0;
}

int lane_loop_mod_fd(lane_loop *l, int fd, int events)
{
    struct lane_fdentry *e = lane_loop_find_fd(l, fd);
    if (!e) return -1;
    e->events = events;
    return 0;
}

void lane_loop_del_fd(lane_loop *l, int fd)
{
    struct lane_fdentry *e = lane_loop_find_fd(l, fd);
    if (e) e->alive = 0;
}

static struct lane_timer *lane_loop_find_timer(lane_loop *l, int id)
{
    for (size_t i = 0; i < l->ntm; i++)
        if (l->timers[i].alive && l->timers[i].id == id) return &l->timers[i];
    return NULL;
}

int lane_loop_add_timer(lane_loop *l, int timeout_ms, int repeat, lane_loop_timer_cb cb, void *ud)
{
    if (l->ntm == l->captm) {
        size_t cap = l->captm ? l->captm * 2 : 8;
        struct lane_timer *nt = realloc(l->timers, cap * sizeof *nt);
        if (!nt) return -1;
        l->timers = nt;
        l->captm = cap;
    }
    struct lane_timer *t = &l->timers[l->ntm++];
    t->id = l->next_timer_id++;
    t->repeat = repeat;
    t->timeout_ms = timeout_ms;
    t->deadline_ms = lane_now_ms() + timeout_ms;
    t->cb = cb;
    t->ud = ud;
    t->alive = 1;
    return t->id;
}

void lane_loop_del_timer(lane_loop *l, int id)
{
    struct lane_timer *t = lane_loop_find_timer(l, id);
    if (t) t->alive = 0;
}

void lane_loop_quit(lane_loop *l)
{
    l->quit = 1;
}

static void lane_loop_compact(lane_loop *l)
{
    size_t w = 0;
    for (size_t i = 0; i < l->nfd; i++)
        if (l->fds[i].alive) l->fds[w++] = l->fds[i];
    l->nfd = w;
    w = 0;
    for (size_t i = 0; i < l->ntm; i++)
        if (l->timers[i].alive) l->timers[w++] = l->timers[i];
    l->ntm = w;
}

void lane_loop_run(lane_loop *l)
{
    while (!l->quit) {
        lane_loop_compact(l);
        long long now = lane_now_ms();
        long long timeout = -1;
        for (size_t i = 0; i < l->ntm; i++) {
            long long d = l->timers[i].deadline_ms - now;
            if (timeout < 0 || d < timeout) timeout = d;
        }
        if (timeout < 0)
            timeout = -1;
        else if (timeout > 0x7fffffff)
            timeout = 0x7fffffff;

        if (l->nfd > l->capscratch) {
            size_t cap = l->nfd * 2 + 8;
            struct pollfd *ns = realloc(l->scratch, cap * sizeof *ns);
            if (!ns) return;
            l->scratch = ns;
            l->capscratch = cap;
        }
        for (size_t i = 0; i < l->nfd; i++) {
            l->scratch[i].fd = l->fds[i].fd;
            l->scratch[i].events = (short)l->fds[i].events;
            l->scratch[i].revents = 0;
        }

        int pr = poll(l->scratch, (nfds_t)l->nfd, (int)timeout);
        if (pr < 0) {
            if (errno == EINTR) continue;
            return;
        }

        if (pr > 0) {
            for (size_t i = 0; i < l->nfd && pr > 0; i++) {
                if (!l->fds[i].alive) continue;
                if (!l->scratch[i].revents) continue;
                pr--;
                if (l->fds[i].cb) l->fds[i].cb(l, l->fds[i].fd, l->fds[i].ud);
            }
        }

        now = lane_now_ms();
        for (size_t i = 0; i < l->ntm; i++) {
            struct lane_timer *t = &l->timers[i];
            if (!t->alive) continue;
            if (t->deadline_ms > now) continue;
            lane_loop_timer_cb cb = t->cb;
            void *ud = t->ud;
            if (t->repeat) {
                t->deadline_ms = now + t->timeout_ms;
            } else {
                t->alive = 0;
            }
            if (cb) cb(l, ud);
        }
    }
    lane_loop_compact(l);
}
