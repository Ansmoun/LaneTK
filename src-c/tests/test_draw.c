#include "lane/draw.h"
#include "lane/golden.h"
#include "lane/group.h"
#include "lane/widget.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

static const char *GDIR = "tests/goldens";

static void test_color(void)
{
    lane_color c;
    CHECK(lane_color_parse(&c, "#ff8000") == 0);
    CHECK(c.r > 0.995 && c.r <= 1.0);
    CHECK(c.g > 0.49 && c.g < 0.51);
    CHECK(c.b < 0.01);
    CHECK(c.a == 1.0);
    CHECK(lane_color_parse(&c, "ff8000") == -1);
    CHECK(lane_color_parse(&c, "#ff80") == -1);
    CHECK(lane_color_parse(&c, "#zz8000") == -1);
    CHECK(lane_color_parse(&c, NULL) == -1);
}

static void custom_box_draw(lane_widget *w, lane_draw *d)
{
    lane_color blue = lane_color_rgba(0.2, 0.4, 0.9, 1.0);
    lane_color white = lane_color_rgba(1.0, 1.0, 1.0, 1.0);
    lane_draw_rect(d, w->x, w->y, w->w, w->h, blue);
    lane_draw_rect_outline(d, w->x + 4, w->y + 4, w->w - 8, w->h - 8, white, 2.0);
    lane_draw_line(d, w->x + 4, w->y + 4, w->x + w->w - 4, w->y + w->h - 4, white, 1.0);
}

static void test_golden_shapes(void)
{
    lane_draw d;
    CHECK(lane_draw_init_image(&d, 160, 90) == 0);

    lane_widget *root = lane_panel_new(lane_color_rgba(0.1, 0.1, 0.12, 1.0));
    root->w = 160;
    root->h = 90;

    lane_widget *box = lane_widget_new(custom_box_draw);
    box->x = 20;
    box->y = 15;
    box->w = 120;
    box->h = 60;
    lane_widget_add_child(root, box);

    lane_widget_render(root, &d);

    int diff = -1;
    int r = lane_golden_check(d.surface, GDIR, "shapes-160x90", &diff);
    if (getenv("LANE_GOLDEN_UPDATE")) {
        CHECK(r == 0);
    } else {
        CHECK(r == 0);
        CHECK(diff == 0);
    }

    lane_widget_free(root);
    lane_draw_finish(&d);
}

static void test_golden_determinism(void)
{
    for (int run = 0; run < 2; run++) {
        lane_draw a, b;
        CHECK(lane_draw_init_image(&a, 80, 50) == 0);
        CHECK(lane_draw_init_image(&b, 80, 50) == 0);

        lane_color c = lane_color_rgba(0.9, 0.3, 0.2, 1.0);
        for (int i = 0; i < 2; i++) {
            lane_draw *dd = i ? &b : &a;
            lane_draw_clear(dd, lane_color_rgba(0, 0, 0, 1));
            lane_draw_rect(dd, 5 + i * 0, 5, 30, 20, c);
            lane_draw_line(dd, 0, 0, 79, 49, lane_color_rgba(0, 1, 0, 1), 1.0);
        }

        cairo_surface_flush(a.surface);
        cairo_surface_flush(b.surface);
        const unsigned char *da = cairo_image_surface_get_data(a.surface);
        const unsigned char *db = cairo_image_surface_get_data(b.surface);
        CHECK(memcmp(da, db, (size_t)80 * 4 * 50) == 0);

        lane_draw_finish(&a);
        lane_draw_finish(&b);
    }
}

static int clicks = 0;

static void on_btn(lane_widget *w, double x, double y, void *ud)
{
    (void)w;
    (void)x;
    (void)y;
    int *n = ud;
    (*n)++;
}

static void test_widget(void)
{
    lane_widget *root = lane_panel_new(lane_color_rgba(0, 0, 0, 1));
    root->w = 200;
    root->h = 100;

    lane_widget *btn = lane_button_simple_new(lane_color_rgba(0.2, 0.2, 0.2, 1),
                                       lane_color_rgba(1, 1, 1, 1),
                                       "DejaVu Sans 10", "OK", on_btn, &clicks);
    btn->x = 50;
    btn->y = 30;
    btn->w = 100;
    btn->h = 40;
    lane_widget_add_child(root, btn);

    lane_widget *lbl = lane_label_new("DejaVu Sans 10", lane_color_rgba(1, 1, 1, 1), "hola");
    lbl->x = 10;
    lbl->y = 10;
    lane_widget_add_child(root, lbl);

    CHECK(lbl->min_w > 0 && lbl->min_h > 0);
    double lbl_w0 = lbl->min_w;
    lane_label_set_text(lbl, "hola mundo mas largo");
    CHECK(lbl->min_w > lbl_w0);
    CHECK(lbl->max_w == 10000 && lbl->max_h == 10000);

    CHECK(btn->min_w > 0 && btn->min_h > 0);
    CHECK(btn->max_w == btn->min_w && btn->max_h == btn->min_h);

    lane_group *g = lane_group_new(1, 8, 0);
    lane_widget *ga = lane_label_new("DejaVu Sans 10", lane_color_rgba(1, 1, 1, 1), "izquierda");
    lane_widget *gb = lane_label_new("DejaVu Sans 10", lane_color_rgba(1, 1, 1, 1), "centro");
    lane_widget *gc = lane_label_new("DejaVu Sans 10", lane_color_rgba(1, 1, 1, 1), "derecha");
    lane_group_add(g, ga, 1);
    lane_group_add(g, gb, 0);
    lane_group_add(g, gc, 1);
    lane_group_layout(g, 0, 0, 280, 30);
    CHECK(gb->min_w > 0);
    CHECK(ga->w >= ga->min_w && gb->w >= gb->min_w && gc->w >= gc->min_w);
    CHECK(ga->x + ga->w <= gb->x && gb->x + gb->w <= gc->x);
    lane_group_free(g);

    CHECK(lane_widget_hit(root, 100, 50) == btn);
    CHECK(lane_widget_hit(root, 10, 10) == root);
    CHECK(lane_widget_hit(root, 300, 300) == NULL);

    CHECK(lane_widget_click(root, 100, 50) == 1);
    CHECK(clicks == 1);
    CHECK(lane_widget_click(root, 5, 5) == 0);
    CHECK(clicks == 1);

    lane_widget *invisible = lane_button_simple_new(lane_color_rgba(0, 0, 0, 1), lane_color_rgba(1, 1, 1, 1),
                                             "DejaVu Sans 10", "X", on_btn, &clicks);
    invisible->visible = 0;
    invisible->x = 150;
    invisible->y = 60;
    invisible->w = 40;
    invisible->h = 30;
    lane_widget_add_child(root, invisible);
    CHECK(lane_widget_hit(root, 160, 70) != invisible);
    CHECK(lane_widget_hit(root, 160, 70) == root);
    CHECK(lane_widget_click(root, 160, 70) == 0);
    CHECK(clicks == 1);

    lane_draw td;
    CHECK(lane_draw_init_image(&td, 200, 100) == 0);
    lane_widget_render(root, &td);
    lane_draw_finish(&td);

    lane_widget_free(root);
}

static void test_text_extent(void)
{
    lane_draw d;
    CHECK(lane_draw_init_image(&d, 300, 100) == 0);

    double w1 = 0, h1 = 0, w2 = 0, h2 = 0;
    lane_draw_text_extent(&d, "DejaVu Sans 12", "hola", &w1, &h1);
    lane_draw_text_extent(&d, "DejaVu Sans 12", "hola mundo", &w2, &h2);
    CHECK(w1 > 0 && h1 > 0);
    CHECK(w2 > w1);
    CHECK(h2 == h1);

    lane_draw_text_extent(&d, "DejaVu Sans 12", "", &w1, NULL);
    CHECK(w1 == 0);

    lane_draw_text(&d, 10, 10, "DejaVu Sans 12", lane_color_rgba(1, 1, 1, 1), "render no crashea");
    lane_draw_text(&d, 0, 0, NULL, lane_color_rgba(1, 1, 1, 1), NULL);

    lane_draw_finish(&d);
}

static void test_xcb_draw_smoke(void)
{
    lane_xwin w;
    if (lane_xwin_open(&w, NULL) != 0) {
        printf("test_draw: xcb smoke SKIP (sin X)\n");
        return;
    }
    lane_draw d;
    CHECK(lane_draw_init_xcb(&d, &w) == 0);
    CHECK(d.w > 0 && d.h > 0);
    lane_draw_clear(&d, lane_color_rgba(0, 0, 0, 1));
    lane_draw_rect(&d, 10, 10, 50, 30, lane_color_rgba(1, 0, 0, 1));
    lane_draw_text(&d, 20, 20, "DejaVu Sans 12", lane_color_rgba(1, 1, 1, 1), "xcb+pango");
    lane_draw_flush_xcb(&d);
    lane_draw_finish(&d);
    lane_xwin_close(&w);
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "--golden-dir")) GDIR = argv[2];
    test_color();
    test_golden_shapes();
    test_golden_determinism();
    test_widget();
    test_text_extent();
    test_xcb_draw_smoke();

    if (n_fail) {
        fprintf(stderr, "test_draw: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_draw: TODO OK\n");
    return 0;
}
