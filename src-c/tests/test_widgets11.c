#include "lane/contextmenu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lane/draw.h"

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static int actions[8];
static int closes;
static double outside_x = -1, outside_y = -1;

static void on_action(int id, void *ud)
{
    (void)ud;
    if (id >= 0 && id < 8) actions[id]++;
}

static void on_close(void *ud)
{
    (void)ud;
    closes++;
}

static void on_outside(double gx, double gy, int button, void *ud)
{
    (void)button; (void)ud;
    outside_x = gx;
    outside_y = gy;
}

static lane_mt_menu *build_items(void)
{
    lane_mt_menu *items = lane_mt_menu_new();
    lane_mt_item *hd = lane_mt_add(items, "seccion", 0);
    lane_mt_item_set_header(hd, 1);
    lane_mt_add(items, "Abrir", 1);
    lane_mt_item *aw = lane_mt_add(items, "Abrir con", 2);
    lane_mt_menu *sub = lane_mt_item_submenu(aw);
    lane_mt_add(sub, "Geany", 3);
    lane_mt_add(items, "---", 0);
    lane_mt_item *sep = lane_mt_add_sep(items);
    (void)sep;
    lane_mt_item *dis = lane_mt_add(items, "Borrar", 4);
    lane_mt_item_set_enabled(dis, 0);
    return items;
}

int main(void)
{
    lane_draw d;
    lane_draw_init_image(&d, 800, 600);

    lane_contextmenu *cm = lane_contextmenu_new();
    CHECK(cm != NULL);
    lane_contextmenu_set_action_cb(cm, on_action, NULL);
    lane_contextmenu_set_close_cb(cm, on_close, NULL);
    lane_contextmenu_set_click_outside_cb(cm, on_outside, NULL);
    CHECK(!lane_contextmenu_is_open(cm));

    lane_contextmenu_show(cm, &d, 500, 500, build_items(), 800, 600);
    CHECK(lane_contextmenu_is_open(cm));
    double cx, cy, cw, ch;
    lane_contextmenu_geometry(cm, &cx, &cy, &cw, &ch);
    CHECK(cw >= 180);
    CHECK(cx + cw <= 800);
    CHECK(cy + ch <= 600);
    lane_contextmenu_draw(cm, &d);
    cairo_surface_flush(d.surface);

    lane_contextmenu_press(cm, cx + 20, cy + 6 + 26 + 13, 1);
    lane_contextmenu_release(cm, cx + 20, cy + 6 + 26 + 13, 1);
    CHECK(actions[1] == 1);
    CHECK(!lane_contextmenu_is_open(cm));
    CHECK(closes == 1);

    lane_contextmenu_show(cm, &d, 500, 500, build_items(), 800, 600);
    lane_contextmenu_geometry(cm, &cx, &cy, &cw, &ch);
    lane_contextmenu_key(cm, "Escape");
    CHECK(!lane_contextmenu_is_open(cm));
    CHECK(closes == 2);

    lane_contextmenu_show(cm, &d, 500, 500, build_items(), 800, 600);
    lane_contextmenu_geometry(cm, &cx, &cy, &cw, &ch);
    lane_contextmenu_press(cm, 100, 100, 1);
    CHECK(outside_x == 100 && outside_y == 100);
    lane_contextmenu_release(cm, 100, 100, 1);
    CHECK(!lane_contextmenu_is_open(cm));
    CHECK(closes == 3);

    lane_contextmenu_show(cm, &d, 500, 500, build_items(), 800, 600);
    lane_contextmenu_geometry(cm, &cx, &cy, &cw, &ch);
    double aw_y = cy + 6 + 2 * 26;
    lane_contextmenu_mouse_move(cm, cx + 20, aw_y + 13);
    CHECK(lane_contextmenu_is_open(cm));
    double sx, sy, sw, sh;
    CHECK(cm->submenu != NULL);
    lane_contextmenu_geometry(cm->submenu, &sx, &sy, &sw, &sh);
    CHECK(sw >= 180);
    lane_contextmenu_draw(cm, &d);
    cairo_surface_flush(d.surface);
    lane_contextmenu_press(cm->submenu, sx + 20, sy + 6 + 13, 1);
    lane_contextmenu_release(cm->submenu, sx + 20, sy + 6 + 13, 1);
    CHECK(actions[3] == 1);
    CHECK(!lane_contextmenu_is_open(cm));
    CHECK(closes == 4);

    lane_contextmenu_show(cm, &d, 500, 500, build_items(), 800, 600);
    lane_contextmenu_geometry(cm, &cx, &cy, &cw, &ch);
    lane_contextmenu_press(cm, cx + 20, cy + 6 + 5 * 26 + 13, 1);
    lane_contextmenu_release(cm, cx + 20, cy + 6 + 5 * 26 + 13, 1);
    CHECK(actions[4] == 0);
    CHECK(!lane_contextmenu_is_open(cm));

    lane_contextmenu_set_style(cm, "DejaVu Sans 11", 30, 16, 8, 200);
    lane_contextmenu_set_colors(cm,
                                lane_color_rgba(0, 0, 0, 1),
                                lane_color_rgba(1, 1, 1, 1),
                                lane_color_rgba(0.5, 0.5, 0.5, 1),
                                lane_color_rgba(0.9, 0.7, 0.3, 1),
                                lane_color_rgba(0.3, 0.3, 0.3, 1));
    lane_contextmenu_show(cm, &d, 10, 10, build_items(), 800, 600);
    lane_contextmenu_geometry(cm, &cx, &cy, &cw, &ch);
    CHECK(cw >= 200);
    lane_contextmenu_draw(cm, &d);
    cairo_surface_flush(d.surface);
    lane_contextmenu_close(cm);

    lane_contextmenu_free(cm);
    lane_draw_finish(&d);
    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
