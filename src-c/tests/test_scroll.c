#include "lane/scroll.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static char item_a, item_b, item_c, item_d, item_e;

static void change_rec(lane_scrollview *v, double off, double offmax,
                       double offx, double offxmax, void *ud)
{
    (void)v;
    double *rec = ud;
    rec[0] = off; rec[1] = offmax; rec[2] = offx; rec[3] = offxmax;
}

int main(void)
{
    lane_scrollview *v = lane_scrollview_new(18, NULL);
    CHECK(v != NULL, "scrollview new");

    void *items[5] = { &item_a, &item_b, &item_c, &item_d, &item_e };
    lane_scrollview_set_view_size(v, 100, 50);
    lane_scrollview_set_items(v, items, 5);
    CHECK(lane_scrollview_count(v) == 5, "set_items count");
    CHECK(lane_scrollview_offset_max(v) == 40, "offset_max = n*row - view");

    double rec[4] = { -1, -1, -1, -1 };
    lane_scrollview_set_change_cb(v, change_rec, rec);
    lane_scrollview_set_offset(v, 1000, 0);
    CHECK(fabs(lane_scrollview_offset(v) - 40) < 0.01, "clamp al max");
    CHECK(rec[0] == 40 && rec[1] == 40, "change cb notificado");

    lane_scrollview_set_offset(v, -50, 0);
    CHECK(fabs(lane_scrollview_offset(v)) < 0.01, "clamp a 0");

    lane_scrollview_set_offset(v, 0, 0);
    CHECK(lane_scrollview_index_at(v, 5) == 0, "index_at fila 0");
    CHECK(lane_scrollview_index_at(v, 100) == -1, "index_at fuera");

    lane_scrollview_set_content_width(v, 300);
    CHECK(lane_scrollview_offset_x(v) == 0, "offset_x inicial 0");
    lane_scrollview_set_offset_x(v, 500, 0);
    CHECK(lane_scrollview_offset_x(v) == 200, "offset_x clamp a content_w - view");

    lane_scrollview_wheel(v, 5);
    CHECK(fabs(lane_scrollview_offset(v) - 40) < 0.01,
          "wheel abajo = 3 filas, clamp al max");

    void *sub[2] = { &item_a, &item_b };
    lane_scrollview_set_items(v, sub, 2);
    CHECK(lane_scrollview_count(v) == 2, "reemplazo de items");
    CHECK(lane_scrollview_offset(v) == 0, "offset re-clamped tras acortar");

    lane_scrollview_free(v);

    lane_widget *content = lane_panel_new(lane_color_rgba(0, 0, 0, 1));
    lane_scrollview *vc = lane_scrollview_new_content(content, 300);
    lane_scrollview_set_view_size(vc, 100, 100);
    CHECK(lane_scrollview_offset_max(vc) == 200, "modo content: content_h - view");
    lane_scrollview_set_content_height(vc, 50);
    CHECK(lane_scrollview_offset_max(vc) == 0, "content_h < view -> max 0");
    lane_scrollview_free(vc);

    lane_scrollbar *b = lane_scrollbar_new(1, 12);
    CHECK(!lane_scrollbar_is_visible(b), "auto-hide con max 0");
    lane_scrollbar_set_offset_max(b, 300);
    CHECK(lane_scrollbar_is_visible(b), "visible con max > 0");
    lane_scrollbar_set_offset(b, 5000, 0);
    CHECK(lane_scrollbar_offset_get(b) == 300, "bar clamp al max");

    lane_scrollview *v2 = lane_scrollview_new(18, NULL);
    void *its[10];
    for (int i = 0; i < 10; i++) its[i] = &item_a;
    lane_scrollview_set_view_size(v2, 100, 50);
    lane_scrollview_set_items(v2, its, 10);
    lane_scrolllink_bind(v2, b);
    lane_scrollview_set_offset(v2, 100, 0);
    CHECK(lane_scrollbar_offset_get(b) == 100, "link: bar sigue al view");
    lane_scrollbar_wheel(b, 4);
    CHECK(fabs(lane_scrollview_offset(v2) - 40) < 0.01,
          "link: wheel en bar mueve view");

    lane_scrollbar_set_step(b, 25);
    lane_scrollbar_press(b, 0, 5, 1);
    lane_scrollbar_release(b);
    lane_scrollbar_set_auto_hide(b, 0);
    CHECK(lane_scrollbar_is_visible(b), "auto_hide off siempre visible");

    lane_scrollbar_free(b);
    lane_scrollview_free(v2);

    if (fails) { printf("%d fallos\n", fails); return 1; }
    printf("TODO OK\n");
    return 0;
}
