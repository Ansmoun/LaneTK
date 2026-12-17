#include "lane/menutree.h"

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

static lane_mt_menu *build_root(void)
{
    lane_mt_menu *root = lane_mt_menu_new();
    lane_mt_add(root, "Archivo", 0);
    lane_mt_item *ed = lane_mt_add(root, "Editar", 1);
    lane_mt_add_sep(root);
    lane_mt_item *dis = lane_mt_add(root, "Deshabilitado", 2);
    lane_mt_item_set_enabled(dis, 0);
    lane_mt_add(root, "Salir", 3);
    lane_mt_menu *sub = lane_mt_item_submenu(ed);
    lane_mt_add(sub, "Copiar", 4);
    lane_mt_add(sub, "Pegar", 5);
    return root;
}

int main(void)
{
    lane_draw d;
    lane_draw_init_image(&d, 800, 600);

    lane_menutree *mt = lane_menutree_new();
    CHECK(mt != NULL);
    lane_menutree_set_action_cb(mt, on_action, NULL);
    lane_menutree_set_close_cb(mt, on_close, NULL);
    CHECK(!lane_menutree_is_open(mt));

    lane_menutree_show(mt, &d, 10, 10, build_root(), 800, 600);
    CHECK(lane_menutree_is_open(mt));
    double gx, gy, gw, gh;
    lane_menutree_geometry(mt, &gx, &gy, &gw, &gh);
    CHECK(gx == 10 && gy == 10);
    CHECK(gw >= 180);
    CHECK(gh == 4 * 26 + 1 + 12);

    lane_menutree_draw(mt, &d);
    cairo_surface_flush(d.surface);

    lane_menutree_mouse_move(mt, 20 - gx, 20 - gy);
    lane_menutree_press(mt, 20 - gx, 20 - gy, 1);
    CHECK(actions[0] == 1);
    CHECK(!lane_menutree_is_open(mt));
    CHECK(closes == 1);

    lane_menutree_show(mt, &d, 10, 10, lane_mt_menu_new(), 800, 600);
    CHECK(lane_menutree_is_open(mt));
    lane_menutree_key(mt, "Escape");
    CHECK(!lane_menutree_is_open(mt));
    CHECK(closes == 2);

    lane_menutree_show(mt, &d, 10, 10, build_root(), 800, 600);
    lane_menutree_press(mt, 500 - gx, 500 - gy, 1);
    CHECK(!lane_menutree_is_open(mt));
    CHECK(closes == 3);

    lane_menutree_show(mt, &d, 10, 10, build_root(), 800, 600);
    lane_menutree_geometry(mt, &gx, &gy, &gw, &gh);
    double item_h = 26, pad_y = 6;
    double rw = gw;
    lane_menutree_mouse_move(mt, 20 - gx, gy + pad_y + item_h + 13 - gy);
    CHECK(lane_menutree_is_open(mt));
    double gx2, gy2, gw2, gh2;
    lane_menutree_geometry(mt, &gx2, &gy2, &gw2, &gh2);
    CHECK(gw2 > gw);
    lane_menutree_draw(mt, &d);
    cairo_surface_flush(d.surface);
    double sub_x = gx + rw - 4;
    double sub_y = gy + item_h + pad_y + pad_y + 13;
    lane_menutree_press(mt, sub_x + 20 - gx2, sub_y - gy2, 1);
    CHECK(actions[4] == 1);
    CHECK(!lane_menutree_is_open(mt));
    CHECK(closes == 4);

    lane_menutree_set_colors(mt,
                             lane_color_rgba(0, 0, 0, 1),
                             lane_color_rgba(1, 1, 1, 1),
                             lane_color_rgba(0.5, 0.5, 0.5, 1),
                             lane_color_rgba(0.9, 0.7, 0.3, 1),
                             lane_color_rgba(0.3, 0.3, 0.3, 1));
    lane_mt_menu *r2 = lane_mt_menu_new();
    lane_mt_item *b = lane_mt_add(r2, "Bold", 6);
    lane_mt_item_set_bold(b, 1);
    lane_mt_item_set_color(lane_mt_add(r2, "Rojo", 7),
                           lane_color_rgba(1, 0, 0, 1));
    lane_menutree_show(mt, &d, 700, 500, r2, 800, 600);
    lane_menutree_geometry(mt, &gx, &gy, &gw, &gh);
    CHECK(gx + gw <= 800);
    CHECK(gy + gh <= 600);
    lane_menutree_draw(mt, &d);
    cairo_surface_flush(d.surface);
    lane_menutree_close(mt);

    lane_menutree_free(mt);
    lane_draw_finish(&d);
    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
