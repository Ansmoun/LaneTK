#include "lane/anim.h"
#include "lane/entry.h"
#include "lane/group.h"
#include "lane/loop.h"
#include "lane/server.h"
#include "lane/pages.h"
#include "lane/widget.h"
#include "lane/window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

typedef struct {
    int moves, presses, releases, wheels, clicks, keys, focuses;
    double x, y;
    int button;
} event_ctx;

static void ev_move(lane_widget *w, double x, double y, void *ud)
{
    (void)w;
    event_ctx *c = ud;
    c->moves++;
    c->x = x;
    c->y = y;
}

static void ev_press(lane_widget *w, double x, double y, int button, void *ud)
{
    (void)w;
    event_ctx *c = ud;
    c->presses++;
    c->x = x;
    c->y = y;
    c->button = button;
}

static void ev_release(lane_widget *w, double x, double y, int button, void *ud)
{
    (void)w;
    event_ctx *c = ud;
    c->releases++;
    c->x = x;
    c->y = y;
    c->button = button;
}

static void ev_wheel(lane_widget *w, int direction, void *ud)
{
    (void)w;
    event_ctx *c = ud;
    c->wheels++;
    c->button = direction;
}

static void ev_click(lane_widget *w, double x, double y, void *ud)
{
    (void)w;
    (void)x;
    (void)y;
    event_ctx *c = ud;
    c->clicks++;
}

static int ev_key(lane_widget *w, uint32_t keysym, const char *text,
                  unsigned mods, int pressed, void *ud)
{
    (void)w;
    (void)keysym;
    (void)text;
    (void)mods;
    event_ctx *c = ud;
    if (pressed) c->keys++;
    return 1;
}

static void ev_focus(lane_widget *w, int value, void *ud)
{
    (void)w;
    event_ctx *c = ud;
    if (value) c->focuses++;
}

static lane_widget *event_widget(event_ctx *ctx)
{
    lane_widget *w = lane_widget_new(NULL);
    if (!w) return NULL;
    w->x = 10;
    w->y = 10;
    w->w = 40;
    w->h = 20;
    w->min_w = 40;
    w->min_h = 20;
    w->max_w = 40;
    w->max_h = 20;
    w->cud = ctx;
    w->event_ud = ctx;
    w->on_mouse_move = ev_move;
    w->on_mouse_press = ev_press;
    w->on_mouse_release = ev_release;
    w->on_wheel = ev_wheel;
    w->on_click = ev_click;
    w->on_key = ev_key;
    w->on_focus = ev_focus;
    return w;
}

static void test_core_utils(void)
{
    CHECK(lane_loop_now_ms() > 0);
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 2, 2);
    CHECK(surface != NULL);
    CHECK(lane_draw_write_png(surface, "/tmp/lane-core-test.png") == 0);
    cairo_surface_t *loaded = cairo_image_surface_create_from_png("/tmp/lane-core-test.png");
    CHECK(cairo_surface_status(loaded) == CAIRO_STATUS_SUCCESS);
    CHECK(cairo_image_surface_get_width(loaded) == 2);
    CHECK(cairo_image_surface_get_height(loaded) == 2);
    cairo_surface_destroy(loaded);
    cairo_surface_destroy(surface);
    remove("/tmp/lane-core-test.png");

    char text[256];
    CHECK(lane_draw_escape("a&b<c>", text, sizeof text) == 0);
    CHECK(strcmp(text, "a&amp;b&lt;c&gt;") == 0);
    CHECK(lane_draw_html_entities("&copy; &euro; &amp; &unknown;",
                                  text, sizeof text) == 0);
    CHECK(strcmp(text, "\xC2\xA9 \xE2\x82\xAC &amp; &unknown;") == 0);
    CHECK(lane_draw_escape("x", text, 1) == -1);
}

static void test_area_basics(void)
{
    lane_widget *w = lane_widget_new(NULL);
    CHECK(w != NULL);
    w->min_w = 10;
    w->min_h = 20;
    w->max_w = 100;
    w->max_h = 200;

    double minw, minh, maxw, maxh;
    lane_widget_ask_min_max(w, 1, 2, 3, 4, &minw, &minh, &maxw, &maxh);
    CHECK(minw == 11 && minh == 22 && maxw == 103 && maxh == 204);

    lane_widget_layout(w, 10, 20, 110, 220);
    CHECK(w->x == 10 && w->y == 20 && w->w == 100 && w->h == 200);
    CHECK(lane_widget_get_width(w) == 100);
    CHECK(lane_widget_get_height(w) == 200);
    double x0, y0, x1, y1;
    lane_widget_get_rect(w, &x0, &y0, &x1, &y1);
    CHECK(x0 == 10 && y0 == 20 && x1 == 110 && y1 == 220);
    CHECK(lane_widget_hit(w, 50, 50) == w);
    CHECK(lane_widget_hit(w, 5, 5) == NULL);
    lane_widget_free(w);
}

static void test_widget_state(void)
{
    event_ctx ctx = {0};
    lane_widget *w = event_widget(&ctx);
    CHECK(w != NULL);
    lane_widget_set_hover(w, 1);
    lane_widget_set_hover(w, 1);
    CHECK(w->hover == 1);
    lane_widget_set_pressed(w, 1);
    CHECK(w->pressed == 1);
    lane_widget_set_focused(w, 1);
    CHECK(w->focused == 1 && ctx.focuses == 1);
    lane_widget_set_focused(w, 0);
    CHECK(w->focused == 0);
    lane_widget_free(w);
}

static lane_widget *fixed_widget(double minw, double minh,
                                 double maxw, double maxh)
{
    lane_widget *w = lane_widget_new(NULL);
    if (!w) return NULL;
    w->min_w = minw;
    w->min_h = minh;
    w->max_w = maxw;
    w->max_h = maxh;
    return w;
}

typedef struct {
    int measures;
    int layouts;
} dynamic_ctx;

static void dynamic_measure(const lane_widget *w, double minw, double minh,
                            double maxw, double maxh, double *out_minw,
                            double *out_minh, double *out_maxw,
                            double *out_maxh)
{
    dynamic_ctx *ctx = w->cud;
    ctx->measures++;
    if (out_minw) *out_minw = minw + 40;
    if (out_minh) *out_minh = minh + 10;
    if (out_maxw) *out_maxw = maxw + 80;
    if (out_maxh) *out_maxh = maxh + 20;
}

static void dynamic_layout(lane_widget *w, double x0, double y0,
                           double x1, double y1)
{
    (void)x0;
    (void)y0;
    (void)x1;
    (void)y1;
    dynamic_ctx *ctx = w->cud;
    ctx->layouts++;
}

static lane_widget *dynamic_widget(dynamic_ctx *ctx)
{
    lane_widget *w = lane_widget_new(NULL);
    if (!w) return NULL;
    w->cud = ctx;
    w->measure = dynamic_measure;
    w->layout = dynamic_layout;
    return w;
}

static void test_group_dynamic_measure(void)
{
    dynamic_ctx ctx = {0};
    lane_group *g = lane_group_new(1, 0, 0);
    lane_widget *a = dynamic_widget(&ctx);
    lane_widget *b = fixed_widget(20, 10, 100, 20);
    CHECK(g != NULL && a != NULL && b != NULL);
    if (!g || !a || !b) return;
    lane_group_add(g, a, 1);
    lane_group_add(g, b, 1);
    lane_widget_layout(g->base, 0, 0, 100, 30);
    CHECK(ctx.measures == 1);
    CHECK(ctx.layouts == 1);
    CHECK(a->x == 0 && a->w == 60);
    CHECK(b->x == 60 && b->w == 40);
    lane_group_free(g);
}

static void test_group_detach(void)
{
    lane_group *g = lane_group_new(1, 0, 0);
    lane_widget *a = fixed_widget(10, 10, 10, 10);
    lane_widget *b = fixed_widget(20, 20, 20, 20);
    lane_widget *c = fixed_widget(30, 30, 30, 30);
    CHECK(g != NULL && a != NULL && b != NULL && c != NULL);
    if (!g || !a || !b || !c) return;
    lane_group_add(g, a, 1);
    lane_group_add(g, b, 1);
    lane_group_add(g, c, 1);
    CHECK(lane_group_remove(g, b) == 1);
    CHECK(b->parent == NULL);
    CHECK(a->parent == g->base && c->parent == g->base);
    CHECK(lane_group_count(g) == 2);
    lane_group_clear(g);
    CHECK(lane_group_count(g) == 0);
    CHECK(a->parent == NULL && c->parent == NULL);
    lane_group_free(g);
    lane_widget_free(a);
    lane_widget_free(b);
    lane_widget_free(c);
}

static void test_group_measure(void)
{
    lane_group *h = lane_group_new(1, 5, 2);
    lane_group_add(h, fixed_widget(10, 20, 100, 200), 1);
    lane_group_add(h, fixed_widget(30, 5, 30, 5), 1);
    double minw, minh, maxw, maxh;
    lane_widget_ask_min_max(h->base, 1, 2, 3, 4,
                            &minw, &minh, &maxw, &maxh);
    CHECK(minw == 50 && minh == 24 && maxw == 142 && maxh == 204);
    lane_group_free(h);

    lane_group *v = lane_group_new(0, 5, 2);
    lane_group_add(v, fixed_widget(10, 20, 100, 200), 1);
    lane_group_add(v, fixed_widget(30, 5, 30, 5), 1);
    lane_widget_ask_min_max(v->base, 1, 2, 3, 4,
                            &minw, &minh, &maxw, &maxh);
    CHECK(minw == 34 && minh == 36 && maxw == 104 && maxh == 218);
    lane_group_free(v);
}

static void test_stack_pages(void)
{
    lane_pages *st = lane_pages_new();
    CHECK(st != NULL);
    lane_widget *a = fixed_widget(10, 20, 100, 200);
    lane_widget *b = fixed_widget(30, 5, 30, 5);
    CHECK(lane_pages_add(st, "a", a) == 0);
    CHECK(lane_pages_add(st, "b", b) == 0);
    CHECK(lane_pages_get_active(st) == NULL);
    CHECK(lane_pages_set_active(st, "a") == 1);
    CHECK(strcmp(lane_pages_get_active(st), "a") == 0);
    CHECK(st->base->nchildren == 1 && st->base->children[0] == a);

    double minw, minh, maxw, maxh;
    lane_widget_ask_min_max(st->base, 1, 2, 3, 4,
                            &minw, &minh, &maxw, &maxh);
    CHECK(minw == 31 && minh == 22 && maxw == 103 && maxh == 204);

    lane_widget_layout(st->base, 0, 0, 100, 100);
    CHECK(a->x == 0 && a->y == 0 && a->w == 100 && a->h == 100);
    CHECK(lane_pages_set_active(st, "b") == 1);
    CHECK(st->base->children[0] == b && a->parent == NULL);
    lane_widget_layout(st->base, 0, 0, 100, 100);
    CHECK(b->x == 0 && b->y == 0 && b->w == 100 && b->h == 100);
    CHECK(lane_pages_remove(st, "b") == 1);
    CHECK(strcmp(lane_pages_get_active(st), "a") == 0);
    CHECK(lane_pages_remove(st, "a") == 1);
    CHECK(lane_pages_get_active(st) == NULL);
    lane_pages_free(st);
}

static void test_group_layout_adapter(void)
{
    lane_group *g = lane_group_new(1, 8, 0);
    lane_widget *a = lane_label_new("DejaVu Sans 10", lane_color_rgba(1, 1, 1, 1), "izquierda");
    lane_widget *b = lane_label_new("DejaVu Sans 10", lane_color_rgba(1, 1, 1, 1), "centro");
    lane_widget *c = lane_label_new("DejaVu Sans 10", lane_color_rgba(1, 1, 1, 1), "derecha");
    lane_group_add(g, a, 1);
    lane_group_add(g, b, 0);
    lane_group_add(g, c, 1);
    lane_widget_layout(g->base, 0, 0, 280, 30);
    CHECK(a->w >= a->min_w && b->w >= b->min_w && c->w >= c->min_w);
    CHECK(a->x + a->w <= b->x && b->x + b->w <= c->x);
    lane_group_free(g);
}

static void test_entry_focus_and_keys(void)
{
    lane_entry *e = lane_entry_new("DejaVu Sans 12");
    CHECK(e != NULL);
    lane_widget_set_focused(e->base, 1);
    CHECK(lane_entry_focused(e) == 1);
    int consumed = e->base->on_key(e->base, 'x', "x", 0, 1, e->base->event_ud);
    CHECK(consumed == 1);
    CHECK(strcmp(lane_entry_text(e), "x") == 0);
    lane_widget_set_focused(e->base, 0);
    consumed = e->base->on_key(e->base, 'y', "y", 0, 1, e->base->event_ud);
    CHECK(consumed == 0);
    CHECK(strcmp(lane_entry_text(e), "x") == 0);
    lane_entry_free(e);
}

static void dummy_server_timer(lane_server *s, void *ud)
{
    (void)s;
    (void)ud;
}

static int global_keys;
static int global_mouse;
static int crossfade_done_calls;
static int crossfade_swaps;
static int rgb_done_calls;
static lane_color rgb_last;

static void on_rgb_color(lane_color color, void *ud)
{
    (void)ud;
    rgb_last = color;
}

static void on_rgb_done(void *ud)
{
    (void)ud;
    rgb_done_calls++;
}

static void on_crossfade_done(void *ud)
{
    (void)ud;
    crossfade_done_calls++;
}

static void on_crossfade_swap(void *ud)
{
    (void)ud;
    crossfade_swaps++;
}

static void win_key(lane_win *w, const lane_key *k, void *ud)
{
    (void)w;
    (void)k;
    (void)ud;
    global_keys++;
}

static void win_mouse(lane_win *w, double x, double y, int button,
                      int state, void *ud)
{
    (void)w;
    (void)x;
    (void)y;
    (void)button;
    (void)state;
    (void)ud;
    global_mouse++;
}

static void test_window_events(void)
{
    lane_server *s = lane_server_open(NULL);
    if (!s) {
        printf("test_core: SKIP ventana (sin servidor X)\n");
        return;
    }
    lane_server_flush(s);
    int timeout_id = lane_server_add_timeout(s, 1000, dummy_server_timer, NULL);
    CHECK(timeout_id > 0);
    lane_server_del_timer(s, timeout_id);

    lane_win_opts opts;
    memset(&opts, 0, sizeof opts);
    opts.kind = LANE_WIN_NORMAL;
    opts.x = 0;
    opts.y = 0;
    opts.w = 120;
    opts.h = 60;
    opts.disable_q_close = 1;
    opts.on_key = win_key;
    opts.on_mouse = win_mouse;
    lane_win *win = lane_win_new(s, &opts);
    CHECK(win != NULL);
    if (!win) {
        lane_server_free(s);
        return;
    }

    event_ctx ctx = {0};
    lane_widget *root = lane_panel_new(lane_color_rgba(0.1, 0.1, 0.1, 1));
    lane_widget *child = event_widget(&ctx);
    lane_widget_add_child(root, child);
    lane_win_set_root(win, root);

    lane_win_set_focus_widget(win, child);
    CHECK(child->focused == 1 && ctx.focuses == 1);
    xcb_key_press_event_t key;
    memset(&key, 0, sizeof key);
    key.response_type = XCB_KEY_PRESS;
    key.detail = 53;
    lane_win_dispatch(win, XCB_KEY_PRESS, (xcb_generic_event_t *)&key);
    CHECK(ctx.keys == 1);
    CHECK(global_keys == 0);
    lane_win_clear_focus_widget(win);
    CHECK(child->focused == 0);
    lane_win_dispatch(win, XCB_KEY_PRESS, (xcb_generic_event_t *)&key);
    CHECK(global_keys == 1);

    xcb_button_press_event_t press;
    memset(&press, 0, sizeof press);
    press.response_type = XCB_BUTTON_PRESS;
    press.detail = 1;
    press.event_x = 15;
    press.event_y = 15;
    lane_win_dispatch(win, XCB_BUTTON_PRESS, (xcb_generic_event_t *)&press);
    CHECK(ctx.presses == 1 && ctx.x == 5 && ctx.y == 5);
    CHECK(child->pressed == 1);
    CHECK(global_mouse == 0);

    xcb_motion_notify_event_t motion;
    memset(&motion, 0, sizeof motion);
    motion.response_type = XCB_MOTION_NOTIFY;
    motion.event_x = 18;
    motion.event_y = 20;
    lane_win_dispatch(win, XCB_MOTION_NOTIFY, (xcb_generic_event_t *)&motion);
    CHECK(ctx.moves == 1 && ctx.x == 8 && ctx.y == 10);

    xcb_button_press_event_t release = press;
    release.response_type = XCB_BUTTON_RELEASE;
    lane_win_dispatch(win, XCB_BUTTON_RELEASE, (xcb_generic_event_t *)&release);
    CHECK(ctx.releases == 1 && ctx.clicks == 1);
    CHECK(child->pressed == 0);

    press.detail = 4;
    lane_win_dispatch(win, XCB_BUTTON_PRESS, (xcb_generic_event_t *)&press);
    CHECK(ctx.wheels == 1 && ctx.button == 4);

    int x = 0, y = 0, w = 0, h = 0;
    lane_win_geometry(win, &x, &y, &w, &h);
    lane_win_move_by(win, 5, 7);
    int nx = 0, ny = 0;
    lane_win_geometry(win, &nx, &ny, NULL, NULL);
    CHECK(nx == x + 5 && ny == y + 7);

    xcb_connection_t *conn = lane_server_conn(s);
    xcb_pixmap_t pixmap = xcb_generate_id(conn);
    xcb_create_pixmap(conn, 1, pixmap, lane_server_root(s), 1, 1);
    lane_win_shape_clear(win, LANE_WIN_SHAPE_BOUNDING);
    lane_win_shape_offset(win, 2, 3, LANE_WIN_SHAPE_BOUNDING);
    lane_win_shape_mask(win, pixmap, 0, 0);
    lane_win_shape_rounded(win, 4.0, 0);
    lane_win_opts other_opts = opts;
    other_opts.x = 200;
    other_opts.y = 200;
    other_opts.w = 20;
    other_opts.h = 20;
    other_opts.on_key = NULL;
    other_opts.on_mouse = NULL;
    lane_win *other = lane_win_new(s, &other_opts);
    CHECK(other != NULL);
    if (other) {
        lane_win_shape_combine(win, other, 0, 0);
        lane_win_free(other);
    }
    xcb_free_pixmap(conn, pixmap);
    xcb_flush(conn);
    CHECK(xcb_connection_has_error(conn) == 0);

    lane_win_draw(win);
    lane_win_add_damage(win, 0, 0, 120, 60);
    CHECK(lane_win_damage_union_ratio(win) == 1.0);
    CHECK(lane_win_damage_covers_most(win) == 1);
    lane_win_draw(win);
    lane_win_add_damage(win, 0, 0, 30, 30);
    CHECK(lane_win_damage_union_ratio(win) < 0.8);
    CHECK(lane_win_damage_covers_most(win) == 0);

    cairo_surface_t *overlay = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 20, 10);
    lane_win_set_overlay(win, overlay, 2, 3, 0.5);
    CHECK(lane_win_damage_covers_most(win) == 1);
    lane_win_clear_overlay(win);
    cairo_surface_destroy(overlay);

    cairo_surface_t *snap = lane_anim_snapshot(root, 120, 60);
    CHECK(snap != NULL);
    if (snap) {
        CHECK(cairo_image_surface_get_width(snap) == 120);
        CHECK(cairo_image_surface_get_height(snap) == 60);
        cairo_surface_destroy(snap);
    }

    lane_anim_init(s, 30);
    lane_anim_crossfade_opts copts;
    memset(&copts, 0, sizeof copts);
    copts.easing = LANE_EASE_LINEAR;
    copts.on_done = on_crossfade_done;
    lane_anim *cf = lane_anim_crossfade(win, root, on_crossfade_swap, NULL,
                                        100, &copts);
    CHECK(cf != NULL && crossfade_swaps == 1);
    lane_anim_pump(0x7fffffffffffffffLL);
    CHECK(crossfade_done_calls == 1);
    lane_win_draw(win);
    CHECK(lane_win_damage_covers_most(win) == 0);

    cf = lane_anim_crossfade(win, root, on_crossfade_swap, NULL, 100, &copts);
    CHECK(cf != NULL && crossfade_swaps == 2);
    lane_anim_cancel(cf);
    CHECK(crossfade_done_calls == 1);
    lane_win_draw(win);
    CHECK(lane_win_damage_covers_most(win) == 0);

    lane_anim *ra = lane_anim_tween_rgb(
        lane_color_rgba(0, 0, 0, 1), lane_color_rgba(1, 0.5, 0.25, 1),
        100, LANE_EASE_LINEAR, on_rgb_color, NULL, on_rgb_done, NULL);
    CHECK(ra != NULL);
    lane_anim_pump(0x7fffffffffffffffLL);
    CHECK(rgb_done_calls == 1);
    CHECK(rgb_last.r == 1.0 && rgb_last.g == 0.5 && rgb_last.b == 0.25);
    ra = lane_anim_tween_rgb(
        lane_color_rgba(0, 0, 0, 1), lane_color_rgba(1, 1, 1, 1),
        100, LANE_EASE_LINEAR, on_rgb_color, NULL, on_rgb_done, NULL);
    CHECK(ra != NULL);
    lane_anim_cancel(ra);
    CHECK(rgb_done_calls == 1);
    lane_anim_stop_all();

    lane_win_free(win);
    lane_widget_free(root);
    lane_server_free(s);
}

int main(void)
{
    test_core_utils();
    test_area_basics();
    test_widget_state();
    test_group_measure();
    test_group_dynamic_measure();
    test_group_detach();
    test_stack_pages();
    test_group_layout_adapter();
    test_entry_focus_and_keys();
    test_window_events();
    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
