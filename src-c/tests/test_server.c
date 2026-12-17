#include "lane/server.h"
#include "lane/window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lane/draw.h"
#include "lane/widget.h"

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static int draw_calls;
static void on_draw(lane_win *win, lane_draw *d, void *ud)
{
    (void)win; (void)ud;
    draw_calls++;
    lane_draw_clear(d, lane_color_rgba(0.1, 0.1, 0.1, 1.0));
}

static int timer_fires;
static void stop_timer(lane_server *s, void *ud)
{
    (void)ud;
    timer_fires++;
    lane_server_stop(s);
}

static int close_calls;
static void on_close(lane_win *win, void *ud)
{
    (void)win; (void)ud;
    close_calls++;
}

static int mouse_calls;
static void on_mouse(lane_win *win, double x, double y, int button,
                     int state, void *ud)
{
    (void)win; (void)x; (void)y; (void)state; (void)ud;
    if (button == 1) mouse_calls++;
}

static int interceptor_hits;
static int interceptor(lane_win *win, double x, double y, int button,
                       void *ud)
{
    (void)win; (void)x; (void)y; (void)button; (void)ud;
    interceptor_hits++;
    return 1;
}

int main(void)
{
    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);
    if (!s) return 1;
    CHECK(lane_server_conn(s) != NULL);
    CHECK(lane_server_screen(s) != NULL);
    CHECK(lane_server_fd(s) >= 0);
    CHECK(lane_server_window_count(s) == 0);

    xcb_atom_t a1 = lane_server_atom(s, "WM_PROTOCOLS");
    xcb_atom_t a2 = lane_server_atom(s, "WM_PROTOCOLS");
    CHECK(a1 != XCB_ATOM_NONE);
    CHECK(a1 == a2);

    lane_win_opts opts;
    memset(&opts, 0, sizeof opts);
    opts.kind = LANE_WIN_MENU;
    opts.x = 10;
    opts.y = 10;
    opts.w = 120;
    opts.h = 60;
    opts.title = "test menu";
    opts.on_draw = on_draw;
    opts.on_close = on_close;
    opts.on_mouse = on_mouse;
    opts.ud = NULL;
    lane_win *w = lane_win_new(s, &opts);
    CHECK(w != NULL);
    if (!w) return 1;
    CHECK(lane_win_id(w) != XCB_NONE);
    CHECK(lane_win_is_destroyed(w) == 0);
    CHECK(lane_server_window_count(s) == 1);
    CHECK(draw_calls >= 1);
    CHECK(lane_win_ewmh_wm_present(w) == 0);

    lane_widget *panel = lane_panel_new(lane_color_rgba(0.1, 0.1, 0.1, 1));
    lane_widget *btn = lane_button_simple_new(
        lane_color_rgba(0.2, 0.2, 0.2, 1), lane_color_rgba(1, 1, 1, 1),
        "DejaVu Sans 10", "OK", NULL, NULL);
    btn->x = 10;
    btn->y = 10;
    btn->w = 40;
    btn->h = 20;
    lane_widget_add_child(panel, btn);
    lane_win_set_root(w, panel);

    lane_win_damage_all(w);
    lane_win_draw(w);
    lane_win_add_damage(w, 0, 0, 30, 30);
    lane_win_draw(w);

    lane_win_move(w, 20, 25);
    lane_win_set_title(w, "test menu 2");
    lane_win_shape_rounded(w, 6.0, 1);
    lane_win_grab_pointer(w);
    lane_win_ungrab_pointer(w);
    int px = -1, py = -1;
    CHECK(lane_win_query_pointer(w, &px, &py) == 0);

    lane_win_set_click_interceptor(w, interceptor, NULL);
    lane_win_set_click_interceptor(w, NULL, NULL);

    lane_server_block_input(s, 5);
    CHECK(lane_server_input_blocked(s) == 1);
    usleep(10 * 1000);
    CHECK(lane_server_input_blocked(s) == 0);

    lane_server_add_timer(s, 50, 1, stop_timer, NULL);
    lane_server_run(s);
    CHECK(timer_fires == 1);
    CHECK(lane_server_window_count(s) == 0);
    CHECK(close_calls >= 1);

    lane_win_opts opts2;
    memset(&opts2, 0, sizeof opts2);
    opts2.kind = LANE_WIN_NORMAL;
    opts2.x = LANE_WIN_POS_CENTER;
    opts2.y = LANE_WIN_POS_CENTER;
    opts2.w = 100;
    opts2.h = 80;
    opts2.disable_q_close = 1;
    opts2.on_close = on_close;
    lane_win *w2 = lane_win_new(s, &opts2);
    CHECK(w2 != NULL);
    CHECK(lane_server_window_count(s) == 1);
    lane_win_set_input_focus(w2);
    lane_win_restore_input_focus(w2);
    lane_win_close(w2, "test");
    CHECK(lane_win_is_destroyed(w2) == 1);
    CHECK(lane_server_window_count(s) == 0);

    lane_server_free(s);
    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
