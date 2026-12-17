#include "lane/group.h"
#include "lane/rows.h"
#include "lane/text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    lane_draw d;
    if (lane_draw_init_image(&d, 400, 200) != 0) {
        printf("FALLA: init image\n");
        return 1;
    }

    lane_group *g = lane_group_new(1, 4, 2);
    CHECK(g != NULL, "group new");
    CHECK(lane_group_count(g) == 0, "group vacio");

    lane_widget *a = lane_widget_new(NULL);
    a->min_w = a->max_w = 40;
    a->min_h = a->max_h = 20;
    lane_widget *b = lane_widget_new(NULL);
    b->min_w = 10;
    b->min_h = 10;
    lane_group_add(g, a, 0);
    lane_group_add(g, b, 1);
    CHECK(lane_group_count(g) == 2, "group add x2");
    CHECK(lane_group_remove(g, b) == 1, "group remove");
    CHECK(lane_group_count(g) == 1, "count tras remove");
    CHECK(lane_group_remove(g, b) == 0, "remove inexistente");
    lane_group_add(g, b, 1);
    CHECK(lane_group_count(g) == 2, "re-add para layout");

    lane_group_layout(g, 0, 0, 400, 100);
    CHECK(a->x == 2 && a->y == 2, "layout rigido en padding");
    CHECK(a->w == 40 && a->h == 96, "rigido mantiene min");
    CHECK(b->w > 40, "flexible absorbe sobrante");
    CHECK(b->x == a->x + a->w + 4, "spacing entre hijos");

    lane_group_clear(g);
    CHECK(lane_group_count(g) == 0, "group clear");
    lane_group_free(g);

    lane_group *v = lane_group_new(0, 0, 0);
    lane_widget *r1 = lane_widget_new(NULL);
    r1->min_h = 20;
    r1->max_h = 20;
    lane_widget *r2 = lane_widget_new(NULL);
    r2->min_h = 10;
    lane_group_add(v, r1, 0);
    lane_group_add(v, r2, 1);
    lane_group_layout(v, 0, 0, 200, 200);
    CHECK(r1->h == 20, "vertical rigido");
    CHECK(r2->h == 180, "vertical flexible toma el resto");
    CHECK(r2->y == 20, "vertical apila");
    lane_group_free(v);

    lane_group *st = lane_group_new(1, 2, 0);
    lane_widget *s1 = lane_widget_new(NULL);
    s1->min_w = 100;
    lane_widget *s2 = lane_widget_new(NULL);
    s2->min_w = 100;
    lane_group_add(st, s1, 0);
    lane_group_add(st, s2, 0);
    lane_group_layout(st, 0, 0, 150, 50);
    CHECK(s1->w == 74, "deficit: flexible escala (74)");
    CHECK(s2->w == 74 && s2->x == 76, "deficit: segundo hijo");
    lane_group_free(st);

    lane_rows *rows = lane_rows_new(48, 110, 60, 16);
    CHECK(rows != NULL, "rows new");
    CHECK(lane_rows_add_row(rows, "wifi", "NET", "wlan0") == 0, "rows add");
    CHECK(lane_rows_add_row(rows, "wifi", "dup", "x") != 0, "rows id duplicado");
    CHECK(lane_rows_add_row(rows, "cpu", "SYS", "cpu") == 0, "rows add 2");
    CHECK(lane_rows_count(rows) == 2, "rows count");
    CHECK(lane_rows_set(rows, "cpu", 37.5, "%.0f%%") == 0, "rows set");
    CHECK(strcmp(rows->values[1], "38%") == 0, "rows formato");
    CHECK(lane_rows_set(rows, "nope", 1, NULL) != 0, "rows set invalido");
    CHECK(lane_rows_set_text(rows, "wifi", "eth0") == 0, "rows set_text");
    CHECK(lane_rows_set_markup(rows, "wifi", "<b>eth0</b>") == 0, "rows set_markup");
    lane_rows_draw(rows, &d, 0, 0, 380, 60);
    lane_rows_draw(rows, &d, 0, 0, 100, 60);
    lane_rows_draw(rows, &d, 0, 0, 380, 20);
    lane_rows_free(rows);

    lane_draw_finish(&d);
    printf(fails ? "%d fallos\n" : "TODO OK\n", fails);
    return fails ? 1 : 0;
}
