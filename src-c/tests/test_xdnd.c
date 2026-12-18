#include "lane/server.h"
#include "lane/window.h"
#include "lane/xdnd.h"

#include <stdio.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static lane_server *srv;
static int drop_called = 0;
static char drop_data[128];
static char drop_type[64];
static double drop_x = -1, drop_y = -1;
static int drag_done = 0;
static int drag_accepted = -1;
static lane_win *win_a, *win_b;
static long long step = 0;

static void on_drop(lane_win *w, const char *type, const char *data,
                    size_t len, double x, double y, void *ud)
{
    (void)w;
    (void)ud;
    drop_called = 1;
    size_t n = len < sizeof drop_data - 1 ? len : sizeof drop_data - 1;
    memcpy(drop_data, data, n);
    drop_data[n] = '\0';
    snprintf(drop_type, sizeof drop_type, "%s", type);
    drop_x = x;
    drop_y = y;
}

static void on_drag_done(int accepted, void *ud)
{
    (void)ud;
    drag_done = 1;
    drag_accepted = accepted;
}

static void stop_cb(lane_server *s, void *ud)
{
    (void)ud;
    lane_server_stop(s);
}

static void step_cb(lane_server *s, void *ud)
{
    (void)ud;
    step++;
    if (step == 1) {
        lane_xdnd_drag_start(win_a, (const char *const[]){ "text/plain" },
                             1, "hola-xdnd", 9, on_drag_done, NULL);
        CHECK(lane_xdnd_drag_active());
    } else if (step == 2) {
        /* puntero fisico sobre B (200,100 100x100) */
        xcb_warp_pointer(lane_server_conn(s), XCB_NONE,
                         lane_server_root(s), 0, 0, 0, 0, 250, 150);
        xcb_flush(lane_server_conn(s));
        lane_xdnd_on_motion(win_a, 250, 150, 1000);
    } else if (step == 4) {
        CHECK(lane_xdnd_drag_active());
        lane_xdnd_on_release(win_a, 1, 2000);
    } else if (step == 8) {
        lane_server_stop(s);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    srv = lane_server_open(NULL);
    CHECK(srv != NULL);

    lane_win_opts ao;
    memset(&ao, 0, sizeof ao);
    ao.kind = LANE_WIN_MENU;
    ao.x = 0;
    ao.y = 0;
    ao.w = 100;
    ao.h = 100;
    win_a = lane_win_new(srv, &ao);
    CHECK(win_a != NULL);

    lane_win_opts bo;
    memset(&bo, 0, sizeof bo);
    bo.kind = LANE_WIN_MENU;
    bo.x = 200;
    bo.y = 100;
    bo.w = 100;
    bo.h = 100;
    win_b = lane_win_new(srv, &bo);
    CHECK(win_b != NULL);

    lane_xdnd_set_target(win_b,
                         (const char *const[]){ "text/plain" }, 1,
                         on_drop, NULL);

    /* escalonados: cada paso necesita vueltas del loop para que los
     * ClientMessage crucen el socket X */
    for (int i = 1; i <= 8; i++)
        lane_server_add_timer(srv, 150 * i, 1, step_cb, NULL);
    lane_server_add_timer(srv, 3000, 1, stop_cb, NULL);

    lane_server_run(srv);

    CHECK(drop_called == 1);
    CHECK(strcmp(drop_data, "hola-xdnd") == 0);
    CHECK(strcmp(drop_type, "text/plain") == 0);
    CHECK(drop_x > 150 && drop_x < 300);
    CHECK(drop_y > 50 && drop_y < 200);
    CHECK(drag_done == 1);
    CHECK(drag_accepted == 1);
    CHECK(lane_xdnd_drag_active() == 0);

    lane_xdnd_clear_target(win_b);
    lane_server_free(srv);

    printf("test_xdnd: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
