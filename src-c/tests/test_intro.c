#include "lane/anim.h"
#include "lane/barrow.h"
#include "lane/dualspark.h"
#include "lane/intro.h"
#include "lane/kv.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void pump_ms(int ms)
{
    for (int acc = 0; acc < ms; acc += 20) {
        lane_anim_pump(now_ms());
        usleep(20000);
    }
}

static void test_kv(void)
{
    lane_kv *kv = lane_kv_new(90, 22);
    CHECK(kv != NULL);
    lane_kv_add_row(kv, "cpu", "CPU", "%d%%");
    lane_kv_set(kv, "cpu", 42);
    CHECK(kv->base->anim_kind == LANE_ANIM_KIND_KV);
    CHECK(kv->base->anim_target == kv);

    lane_intro_reset(kv->base);
    CHECK(kv->alpha == 0);

    lane_intro_play(kv->base);
    CHECK(kv->base->nintro_handles >= 1);

    pump_ms(800);
    CHECK(kv->alpha == 1.0);
    lane_intro_cancel(kv->base);
    CHECK(kv->base->nintro_handles == 0);

    /* gate apagado: reset y play son no-op */
    lane_kv_set_alpha(kv, 0.5);
    lane_intro_set_enabled(0);
    lane_intro_reset(kv->base);
    lane_intro_play(kv->base);
    CHECK(kv->alpha == 0.5);
    CHECK(kv->base->nintro_handles == 0);
    lane_intro_set_enabled(1);

    lane_kv_free(kv);
    lane_anim_stop_all();
}

static void test_barrow(void)
{
    lane_barrow *b = lane_barrow_new(90, 22);
    CHECK(b != NULL);
    lane_barrow_add_row(b, "cpu", "CPU", NULL);
    lane_barrow_add_row(b, "ram", "RAM", NULL);
    lane_barrow_add_row(b, "tmp", "/tmp", NULL);
    lane_barrow_set(b, "cpu", 0.5, 1, "50%");
    lane_barrow_set(b, "ram", 0.3, 1, "30%");
    lane_barrow_set(b, "tmp", 0.1, 1, "10%");
    CHECK(b->base->anim_kind == LANE_ANIM_KIND_BARROW);

    lane_intro_reset(b->base);
    for (int i = 0; i < b->nrows; i++)
        CHECK(b->rows[i].reveal == 0);

    lane_intro_play(b->base);
    CHECK(b->base->nintro_handles >= 1);

    pump_ms(1200);
    for (int i = 0; i < b->nrows; i++)
        CHECK(b->rows[i].reveal == 1.0);
    lane_intro_cancel(b->base);
    CHECK(b->base->nintro_handles == 0);

    lane_barrow_free(b);
    lane_anim_stop_all();
}

static void test_dualspark(void)
{
    lane_dualspark *ds = lane_dualspark_new(32);
    CHECK(ds != NULL);
    CHECK(ds->base->anim_kind == LANE_ANIM_KIND_DUALSPARK);

    /* sin datos: play no hace nada */
    lane_intro_reset(ds->base);
    CHECK(ds->alpha == 0 && ds->reveal == 0);
    CHECK(ds->base->intro_pending == 1);
    lane_intro_play(ds->base);
    CHECK(ds->base->nintro_handles == 0);
    CHECK(ds->base->intro_pending == 1);

    /* con datos: alpha y reveal animan */
    lane_dualspark_push_a(ds, 10);
    lane_dualspark_push_a(ds, 20);
    lane_dualspark_push_b(ds, 5);
    lane_dualspark_push_b(ds, 7);

    lane_intro_reset(ds->base);
    CHECK(ds->alpha == 0 && ds->reveal == 0);
    lane_intro_play(ds->base);
    CHECK(ds->base->nintro_handles == 2);

    pump_ms(1000);
    CHECK(ds->alpha == 1.0);
    pump_ms(500);
    CHECK(ds->reveal == 1.0);
    CHECK(ds->base->intro_pending == 0);
    lane_intro_cancel(ds->base);
    CHECK(ds->base->nintro_handles == 0);

    /* cancel: corta los handles en marcha */
    lane_intro_reset(ds->base);
    lane_intro_play(ds->base);
    CHECK(ds->base->nintro_handles > 0);
    lane_intro_cancel(ds->base);
    CHECK(ds->base->nintro_handles == 0);

    lane_dualspark_free(ds);
    lane_anim_stop_all();
}

static void test_tree(void)
{
    /* walk recursivo: kv dentro de un contenedor */
    lane_kv *kv = lane_kv_new(90, 22);
    lane_kv_add_row(kv, "x", "X", "%d");

    lane_widget *root = lane_panel_new(lane_color_rgba(0, 0, 0, 1));
    lane_widget_add_child(root, kv->base);

    lane_intro_reset(root);
    CHECK(kv->alpha == 0);
    lane_intro_play(root);
    CHECK(kv->base->nintro_handles >= 1);
    lane_intro_cancel(root);
    CHECK(kv->base->nintro_handles == 0);

    lane_widget_free(root);
    lane_anim_stop_all();
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    lane_anim_init(NULL, 30);
    CHECK(lane_anim_is_ready());

    test_kv();
    test_barrow();
    test_dualspark();
    test_tree();

    printf("test_intro: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
