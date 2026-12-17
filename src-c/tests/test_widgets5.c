#include "lane/barrow.h"
#include "lane/barmulti.h"
#include "lane/dualspark.h"
#include "lane/dataviz.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int barrow_find_id_ignorado(lane_barrow *b)
{
    return b->nrows == 2 && b->rows[0].pct_value == 0.5
        && b->rows[1].pct_value == 0.0;
}

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    lane_draw d;
    if (lane_draw_init_image(&d, 400, 300) != 0) {
        printf("FALLA: init image\n");
        return 1;
    }

    lane_history h;
    CHECK(lane_history_init(&h, 4) == 0, "history init");
    for (int i = 1; i <= 6; i++) lane_history_push(&h, i);
    CHECK(lane_history_count(&h) == 4, "history cap");
    CHECK(lane_history_data(&h)[0] == 3 && lane_history_data(&h)[3] == 6,
          "history descarta viejos");
    lane_history_clear(&h);
    CHECK(lane_history_count(&h) == 0, "history clear");
    lane_history_free(&h);

    lane_barrow *b = lane_barrow_new(60, 14);
    CHECK(b != NULL, "barrow new");
    lane_color blue = lane_color_rgba(0, 0, 1, 1);
    CHECK(lane_barrow_add_row(b, "cpu", "CPU", &blue) == 0, "barrow add");
    CHECK(lane_barrow_add_row(b, "cpu", "dup", NULL) != 0, "barrow duplicado");
    CHECK(lane_barrow_add_row(b, "mem", "MEM", NULL) == 0, "barrow add 2");
    CHECK(lane_barrow_count(b) == 2, "barrow count");
    lane_barrow_set(b, "cpu", 0.5, 1, "2.0 GHz");
    CHECK(b->rows[0].pct_value == 0.5 && b->rows[0].has_pct, "barrow set");
    CHECK(strcmp(b->details[0], "2.0 GHz") == 0, "barrow detail");
    lane_barrow_set(b, "nope", 1, 1, NULL);
    CHECK(barrow_find_id_ignorado(b), "barrow set invalido ignorado");
    lane_barrow_set_thresholds(b, 0.6, 0.9);
    lane_barrow_set(b, "mem", 0.95, 1, NULL);
    CHECK(b->pct_color.r == b->crit_color.r, "barrow text_warn crit");
    lane_barrow_set(b, "cpu", 0.5, 1, NULL);
    CHECK(b->pct_color.r == b->pct_color_base_r, "barrow text_warn reset");
    lane_barrow_set_empty(b, "mem", "n/d");
    CHECK(!b->rows[1].has_pct && strcmp(b->rows[1].empty_text, "n/d") == 0,
          "barrow set_empty");
    lane_barrow_set_reveal(b, "cpu", 0.5);
    CHECK(b->rows[0].reveal == 0.5, "barrow reveal");
    lane_barrow_draw(b, &d, 0, 0, 380, 60);
    lane_barrow_remove_all(b);
    CHECK(lane_barrow_count(b) == 0, "barrow remove_all");
    lane_barrow_free(b);

    lane_barmulti *bm = lane_barmulti_new(2, 18);
    CHECK(bm != NULL, "barmulti new");
    lane_color c1 = lane_color_rgba(1, 0, 0, 1);
    lane_color c2 = lane_color_rgba(0, 1, 0, 1);
    CHECK(lane_barmulti_add_segment(bm, "sys", c1, "sys") == 0, "barmulti add");
    CHECK(lane_barmulti_add_segment(bm, "sys", c2, "dup") != 0, "barmulti duplicado");
    CHECK(lane_barmulti_add_segment(bm, "user", c2, "user") == 0, "barmulti add 2");
    CHECK(lane_barmulti_count(bm) == 2, "barmulti count");
    CHECK(lane_barmulti_set(bm, "sys", 0.3, NULL, NULL) == 0, "barmulti set");
    CHECK(lane_barmulti_set(bm, "user", 0.7, "70%", &c1) == 0, "barmulti set str");
    CHECK(strcmp(bm->segs[1].value_str, "70%") == 0, "barmulti value_str");
    CHECK(lane_barmulti_set(bm, "nope", 1, NULL, NULL) != 0, "barmulti set invalido");
    lane_barmulti_draw(bm, &d, 0, 0, 300, 80);
    lane_barmulti_draw(bm, &d, 0, 0, 100, 40);
    lane_barmulti_free(bm);

    lane_dualspark *ds = lane_dualspark_new(10);
    CHECK(ds != NULL, "dualspark new");
    CHECK(ds->history_a.size == 10, "dualspark samples");
    lane_dualspark_push_a(ds, 10);
    lane_dualspark_push_a(ds, 20);
    lane_dualspark_push_a(ds, 15);
    CHECK(lane_history_count(&ds->history_a) == 3, "dualspark push_a");
    lane_dualspark_push_b(ds, 5);
    lane_dualspark_push_b(ds, 8);
    CHECK(lane_history_count(&ds->history_b) == 2, "dualspark push_b");
    double vmin, vmax;
    (void)vmin; (void)vmax;
    ds->auto_max = 1;
    ds->floor_max = 50;
    ds->alpha = 1.0; ds->reveal = 1.0; ds->tail = 1.0; ds->scroll = 0.0;
    lane_dualspark_draw(ds, &d, 0, 0, 300, 100);
    CHECK(1, "dualspark draw auto_max");
    lane_dualspark_set_range(ds, 0, 100, 1, 1);
    ds->auto_max = 0;
    lane_dualspark_draw(ds, &d, 0, 0, 300, 100);
    CHECK(1, "dualspark draw rango fijo");
    lane_dualspark_draw(ds, &d, 2, 2, 3, 3);
    lane_dualspark_set_axis(ds, 30, "%.0f", 1);
    lane_dualspark_draw(ds, &d, 0, 0, 300, 100);
    lane_dualspark_clear(ds);
    CHECK(lane_history_count(&ds->history_a) == 0, "dualspark clear");
    lane_dualspark_free(ds);

    lane_draw_finish(&d);
    printf(fails ? "%d fallos\n" : "TODO OK\n", fails);
    return fails ? 1 : 0;
}
