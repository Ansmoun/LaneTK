#include "lane/fs.h"
#include "lane/inotify.h"
#include "lane/mem.h"
#include "lane/signal.h"
#include "lane/xkb.h"
#include "lane/window.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static int inotify_hits;
static char last_name[128];
static void inotify_cb(const char *name, void *ud)
{
    (void)ud;
    inotify_hits++;
    snprintf(last_name, sizeof last_name, "%s", name ? name : "(null)");
}

static void stop_server_cb(lane_server *srv, void *ud)
{
    (void)ud;
    lane_server_stop(srv);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    /* fs */
    lane_fs_stat_t st;
    CHECK(lane_fs_stat("/tmp", &st) == 0);
    CHECK(st.is_dir);
    CHECK(!st.is_file);
    CHECK(lane_fs_is_dir("/tmp"));
    CHECK(!lane_fs_is_dir("/no/existe/seguro/xyz"));
    CHECK(!lane_fs_exists("/no/existe/seguro/xyz"));
    CHECK(lane_fs_stat("", &st) != 0);
    CHECK(lane_fs_size("/no/existe") == -1);
    CHECK(lane_fs_mtime("/no/existe") == -1);
    CHECK(lane_fs_stat("/proc/self/status", &st) == 0 && st.is_file);

    /* xkb */
    lane_xkb *x = lane_xkb_new(NULL);
    CHECK(x != NULL);
    if (x) {
        CHECK(lane_xkb_from_name("Return") == 0xff0d);
        CHECK(lane_xkb_from_name("Escape") == 0xff1b);
        CHECK(lane_xkb_from_name("no-existe-xyz") == 0);
        lane_xkb_mods mods;
        lane_xkb_decode_mods(1 | 4 | 64, &mods);
        CHECK(mods.shift && mods.ctrl && mods.super);
        CHECK(!mods.alt && !mods.num);
        lane_xkb_free(x);
    }

    /* signal: self pid y send invalido */
    CHECK(lane_signal_self_pid() > 1);
    CHECK(!lane_signal_send(-3, LANE_SIGUSR1));

    /* mem */
    CHECK(lane_mem_rss_kb() > 0);

    /* inotify: watch de un archivo temporal + write -> callback */
    {
        const char *tmp = "/tmp/lanetk-test-inotify";
        FILE *f = fopen(tmp, "w");
        CHECK(f != NULL);
        if (f) fclose(f);

        lane_server *s = lane_server_open(NULL);
        if (!s) {
            printf("test_util_sys: sin display X, salto parte server\n");
            printf("%d/%d checks OK\n", checks - failures, checks);
            return failures ? 1 : 0;
        }
        lane_inotify *h = lane_inotify_watch(s, tmp, LANE_IN_MODIFY,
                                             inotify_cb, NULL);
        CHECK(h != NULL);
        CHECK(lane_inotify_fd(h) >= 0);
        lane_win_opts wopts;
        memset(&wopts, 0, sizeof wopts);
        wopts.kind = LANE_WIN_MENU;
        wopts.x = 0;
        wopts.y = 0;
        wopts.w = 40;
        wopts.h = 20;
        wopts.title = "test inotify";
        lane_win *dummy = lane_win_new(s, &wopts);
        CHECK(dummy != NULL);
        if (h) {
            f = fopen(tmp, "a");
            if (f) {
                fputs("x", f);
                fclose(f);
            }
            lane_server_add_timer(s, 150, 1, stop_server_cb, NULL);
            lane_server_run(s);
            CHECK(inotify_hits >= 1);
            lane_inotify_close(h);
            lane_inotify_close(NULL);
        }
        lane_server_free(s);
        unlink(tmp);
    }

    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
