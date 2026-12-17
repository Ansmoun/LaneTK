#include "lane/loop.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

struct pipe_ctx {
    int rfd;
    int wfd;
    int got;
    lane_loop *l;
};

static void on_pipe(lane_loop *l, int fd, void *ud)
{
    (void)fd;
    struct pipe_ctx *c = ud;
    char b;
    ssize_t r = read(c->rfd, &b, 1);
    if (r == 1 && b == 'x') {
        c->got++;
        lane_loop_quit(l);
    }
}

static void fire_write(lane_loop *l, void *ud)
{
    struct pipe_ctx *c = ud;
    (void)!write(c->wfd, "x", 1);
    (void)l;
}

static void test_timer_fd(void)
{
    lane_loop *l = lane_loop_new();
    CHECK(l != NULL);

    int fds[2];
    CHECK(pipe(fds) == 0);

    struct pipe_ctx ctx = { .rfd = fds[0], .wfd = fds[1], .got = 0, .l = l };
    CHECK(lane_loop_add_fd(l, fds[0], 0x001, on_pipe, &ctx) == 0);

    long long t0 = now_ms();
    CHECK(lane_loop_add_timer(l, 50, 0, fire_write, &ctx) > 0);
    lane_loop_run(l);
    long long dt = now_ms() - t0;

    CHECK(ctx.got == 1);
    CHECK(dt >= 40 && dt < 2000);

    lane_loop_del_fd(l, fds[0]);
    close(fds[0]);
    close(fds[1]);
    lane_loop_free(l);
}

struct rep_ctx {
    int ticks;
    int timer_id;
    lane_loop *l;
};

static void on_repeat(lane_loop *l, void *ud)
{
    struct rep_ctx *c = ud;
    c->ticks++;
    if (c->ticks >= 5) lane_loop_quit(l);
}

static void test_repeat_timer(void)
{
    lane_loop *l = lane_loop_new();
    struct rep_ctx ctx = { .ticks = 0, .timer_id = 0, .l = l };

    ctx.timer_id = lane_loop_add_timer(l, 10, 1, on_repeat, &ctx);
    CHECK(ctx.timer_id > 0);

    long long t0 = now_ms();
    lane_loop_run(l);
    long long dt = now_ms() - t0;

    CHECK(ctx.ticks == 5);
    CHECK(dt >= 40 && dt < 2000);

    lane_loop_free(l);
}

static void on_once(lane_loop *l, void *ud)
{
    struct rep_ctx *c = ud;
    c->ticks++;
    lane_loop_quit(l);
}

static void test_del_timer(void)
{
    lane_loop *l = lane_loop_new();
    struct rep_ctx ctx = { .ticks = 0, .timer_id = 0, .l = l };

    int ghost = lane_loop_add_timer(l, 20, 0, on_once, &ctx);
    lane_loop_del_timer(l, ghost);

    int killer = lane_loop_add_timer(l, 80, 0, on_once, &ctx);
    CHECK(killer > 0);

    lane_loop_run(l);
    CHECK(ctx.ticks == 1);

    lane_loop_del_timer(l, killer);
    lane_loop_free(l);
}

static void test_quit_empty(void)
{
    lane_loop *l = lane_loop_new();
    lane_loop_quit(l);
    lane_loop_run(l);
    lane_loop_free(l);
}

int main(int argc, char **argv)
{
    const char *only = argc > 1 ? argv[1] : NULL;
    if (!only || !strcmp(only, "timer_fd")) test_timer_fd();
    if (!only || !strcmp(only, "repeat")) test_repeat_timer();
    if (!only || !strcmp(only, "del")) test_del_timer();
    if (!only || !strcmp(only, "empty")) test_quit_empty();

    if (n_fail) {
        fprintf(stderr, "test_loop: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_loop: TODO OK\n");
    return 0;
}
