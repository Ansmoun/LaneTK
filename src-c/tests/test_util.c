#include "lane/arena.h"
#include "lane/fdutil.h"
#include "lane/log.h"
#include "lane/pathbuf.h"
#include "lane/strbuf.h"

#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

static void test_arena(void)
{
    lane_arena *a = lane_arena_new(1024);
    CHECK(a != NULL);

    void *p1 = lane_arena_alloc(a, 100);
    CHECK(p1 != NULL);
    CHECK(((uintptr_t)p1 % 16) == 0);
    memset(p1, 0xab, 100);

    void *p2 = lane_arena_alloc0(a, 5000);
    CHECK(p2 != NULL);
    for (size_t i = 0; i < 5000; i++) CHECK(((unsigned char *)p2)[i] == 0);

    void *p3 = lane_arena_alloc(a, 0);
    CHECK(p3 != NULL);

    size_t used_before = lane_arena_used(a);
    lane_arena_reset(a);
    CHECK(lane_arena_used(a) < used_before);
    void *p4 = lane_arena_alloc(a, 64);
    CHECK(p4 != NULL);

    lane_arena_free(a);

    CHECK(lane_arena_alloc(NULL, 8) == NULL);
}

static void test_strbuf(void)
{
    lane_strbuf b = {0};
    CHECK(lane_sb_init(&b) == 0);

    CHECK(lane_sb_addf(&b, "hola %s %d", "lane", 42) == 0);
    CHECK(strcmp(lane_sb_cstr(&b), "hola lane 42") == 0);

    CHECK(lane_sb_add(&b, "!", 1) == 0);
    CHECK(strcmp(lane_sb_cstr(&b), "hola lane 42!") == 0);

    for (int i = 0; i < 500; i++)
        CHECK(lane_sb_addf(&b, "%05d", i) == 0);
    CHECK(b.len == 13 + 2500);
    CHECK(lane_sb_cstr(&b)[b.len] == '\0');

    lane_sb_reset(&b);
    CHECK(b.len == 0);
    CHECK(strcmp(lane_sb_cstr(&b), "") == 0);

    CHECK(lane_sb_add(&b, NULL, 0) == 0);
    lane_sb_free(&b);
}

static void test_pathbuf(void)
{
    lane_pathbuf pb;
    CHECK(lane_pb_set(&pb, "%s/%d", "opt", 7) != NULL);
    CHECK(strcmp(lane_pb_cstr(&pb), "opt/7") == 0);

    CHECK(lane_pb_join(&pb, "/lane/%s", "bar") != NULL);
    CHECK(strcmp(lane_pb_cstr(&pb), "opt/7/lane/bar") == 0);

    char big[PATH_MAX + 64];
    memset(big, 'x', sizeof big - 1);
    big[sizeof big - 1] = '\0';
    CHECK(lane_pb_set(&pb, "%s", big) == NULL);
    CHECK(lane_pb_cstr(&pb)[0] == '\0');

    CHECK(lane_pb_home(&pb, ".config/lane") != NULL);
    const char *home = getenv("HOME");
    CHECK(home && strncmp(lane_pb_cstr(&pb), home, strlen(home)) == 0);
    CHECK(strstr(lane_pb_cstr(&pb), ".config/lane") != NULL);
}

static void test_fd(void)
{
    lane_strbuf out = {0};
    lane_sb_init(&out);

    int fds[2];
    CHECK(pipe(fds) == 0);
    CHECK(lane_fd_cloexec(fds[0]) == 0);
    CHECK(lane_fd_nonblock(fds[0], 1) == 0);
    CHECK(lane_fd_nonblock(fds[1], 1) == 0);

    CHECK(lane_fd_read_str(fds[0], &out, 1024) == 0);
    CHECK(out.len == 0);

    CHECK(lane_write_all(fds[1], "abc", 3) == 3);
    char buf[16] = {0};
    CHECK(lane_read_all(fds[0], buf, 3) == 3);
    CHECK(memcmp(buf, "abc", 3) == 0);

    CHECK(lane_write_all(fds[1], "defghi", 6) == 6);
    close(fds[1]);
    CHECK(lane_read_all(fds[0], buf, 6) == 6);
    CHECK(memcmp(buf, "defghi", 6) == 0);
    CHECK(lane_read_all(fds[0], buf, 1) == 0);

    CHECK(lane_fd_read_str(fds[0], &out, 1024) == 0);

    close(fds[0]);
    lane_sb_free(&out);
}

static void test_log(void)
{
    LANE_LOGE("util", "error de prueba %d", 1);
    LANE_LOGW("util", "warn de prueba");
    LANE_LOGI("util", "info de prueba");
    LANE_LOGD("util", "debug oculto por nivel por defecto");
    LANE_LOGE(NULL, "tag NULL tolerado");
}

int main(void)
{
    test_arena();
    test_strbuf();
    test_pathbuf();
    test_fd();
    test_log();

    if (n_fail) {
        fprintf(stderr, "test_util: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_util: TODO OK\n");
    return 0;
}
