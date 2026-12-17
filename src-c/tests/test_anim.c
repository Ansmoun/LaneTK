#include "lane/anim.h"
#include "lane/server.h"
#include "lane/window.h"

#include <math.h>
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

static double last_val;
static int done_calls;
static void apply_val(double eased, double raw, void *ud)
{
    (void)raw;
    (void)ud;
    last_val = eased;
}
static void done_cb(void *ud)
{
    (void)ud;
    done_calls++;
}

static int gate_off;
static int gate_fn(const char *effect, void *ud)
{
    (void)effect;
    (void)ud;
    return gate_off ? 0 : 1;
}

static int order[8];
static int oi;
static void seq_fn(void *ud)
{
    (void)ud;
    order[oi++] = 1;
}

static int cycles;
static void cycle_cb(void *ud)
{
    (void)ud;
    cycles++;
}

static double finals[4];
static int stag_done;
static void stag_apply(double eased, double raw, void *ud)
{
    int i = (int)(raw + 0.5);
    if (i >= 0 && i < 4) ((double *)ud)[i] = eased;
}
static void stag_done_cb(void *ud)
{
    (void)ud;
    stag_done++;
}

static double spr_val;
static int spr_done;
static void spr_apply(double eased, double raw, void *ud)
{
    (void)raw;
    *(double *)ud = eased;
}
static void spr_done_cb(void *ud)
{
    (void)ud;
    spr_done++;
}

static void stop_server_cb(lane_server *s, void *ud)
{
    (void)ud;
    lane_server_stop(s);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    /* easings: valores puntuales y bordes */
    CHECK(lane_ease(LANE_EASE_LINEAR, 0.5) == 0.5);
    CHECK(lane_ease(LANE_EASE_OUT_QUAD, 0.5) == 0.75);
    CHECK(lane_ease(LANE_EASE_IN_QUAD, 0.5) == 0.25);
    CHECK(lane_ease(LANE_EASE_OUT_CUBIC, 0.0) == 0.0);
    CHECK(lane_ease(LANE_EASE_OUT_CUBIC, 1.0) == 1.0);
    CHECK(lane_ease(LANE_EASE_OUT_BACK, 1.0) == 1.0);
    CHECK(lane_ease(LANE_EASE_IN_EXPO, 0.0) == 0.0);
    CHECK(lane_ease(LANE_EASE_OUT_EXPO, 1.0) == 1.0);
    CHECK(lane_ease(LANE_EASE_OUT_BOUNCE, 0.0) == 0.0);
    CHECK(lane_ease(LANE_EASE_OUT_BOUNCE, 1.0) == 1.0);

    lane_anim_init(NULL, 60);
    CHECK(lane_anim_is_ready());
    CHECK(lane_anim_count() == 0);

    /* tween completa y llama on_done */
    {
        done_calls = 0;
        last_val = -1;
        lane_anim *a = lane_anim_tween(0.0, 1.0, 50, LANE_EASE_LINEAR,
                                       apply_val, NULL, done_cb, NULL);
        CHECK(a != NULL);
        CHECK(lane_anim_count() == 1);
        lane_anim_pump(now_ms());
        CHECK(last_val == 0.0);
        usleep(80 * 1000);
        lane_anim_pump(now_ms());
        CHECK(done_calls == 1);
        CHECK(last_val == 1.0);
        CHECK(lane_anim_count() == 0);
    }

    /* delay dispara on_done */
    {
        done_calls = 0;
        lane_anim *a = lane_anim_delay(40, done_cb, NULL);
        CHECK(a != NULL);
        lane_anim_pump(now_ms());
        CHECK(done_calls == 0);
        usleep(70 * 1000);
        lane_anim_pump(now_ms());
        CHECK(done_calls == 1);
    }

    /* cancel: on_done NO se llama */
    {
        done_calls = 0;
        lane_anim *a = lane_anim_tween(0.0, 1.0, 50, LANE_EASE_LINEAR,
                                       apply_val, NULL, done_cb, NULL);
        CHECK(a != NULL);
        lane_anim_cancel(a);
        CHECK(lane_anim_count() == 0);
        usleep(80 * 1000);
        lane_anim_pump(now_ms());
        CHECK(done_calls == 0);
    }

    /* gate off: aplica estado final sincronico */
    {
        done_calls = 0;
        last_val = -1;
        gate_off = 1;
        lane_anim_set_gate(gate_fn, &gate_off);
        lane_anim *a = lane_anim_tween(0.0, 1.0, 50, LANE_EASE_LINEAR,
                                       apply_val, NULL, done_cb, NULL);
        CHECK(a == NULL);
        CHECK(last_val == 1.0);
        CHECK(done_calls == 1);
        gate_off = 0;
        lane_anim_set_gate(NULL, NULL);
    }

    /* secuencia: fn -> tween -> delay */
    {
        done_calls = 0;
        oi = 0;
        lane_anim_step steps[3];
        memset(steps, 0, sizeof steps);
        steps[0].kind = LANE_STEP_FN;
        steps[0].fn = seq_fn;
        steps[1].kind = LANE_STEP_TWEEN;
        steps[1].from = 0;
        steps[1].to = 1;
        steps[1].duration_ms = 40;
        steps[1].easing = LANE_EASE_LINEAR;
        steps[1].apply = apply_val;
        steps[2].kind = LANE_STEP_DELAY;
        steps[2].duration_ms = 30;
        lane_anim *a = lane_anim_sequence(steps, 3, done_cb, NULL);
        CHECK(a != NULL);
        usleep(90 * 1000);
        lane_anim_pump(now_ms());
        usleep(60 * 1000);
        lane_anim_pump(now_ms());
        CHECK(done_calls == 1);
        CHECK(order[0] == 1);
        CHECK(last_val == 1.0);
        lane_anim_stop_all();
    }

    /* loop repeat: al menos 2 ciclos, luego stop_all */
    {
        cycles = 0;
        lane_anim *a = lane_anim_loop(0.0, 1.0, 30, LANE_EASE_LINEAR,
                                      LANE_ANIM_LOOP_REPEAT, apply_val, NULL,
                                      cycle_cb, NULL);
        CHECK(a != NULL);
        CHECK(lane_anim_count() >= 1);
        usleep(100 * 1000);
        lane_anim_pump(now_ms());
        usleep(60 * 1000);
        lane_anim_pump(now_ms());
        CHECK(cycles >= 2);
        lane_anim_stop_all();
        CHECK(lane_anim_count() == 0);
    }

    /* stagger: 4 items llegan al final */
    {
        stag_done = 0;
        for (int i = 0; i < 4; i++) finals[i] = -1;
        double from[4] = { 0, 0, 0, 0 };
        double to[4] = { 1, 2, 3, 4 };
        lane_anim *a = lane_anim_stagger(4, from, to, 40, 10,
                                         LANE_EASE_LINEAR, stag_apply,
                                         finals, stag_done_cb, NULL);
        CHECK(a != NULL);
        usleep(200 * 1000);
        lane_anim_pump(now_ms());
        CHECK(stag_done == 1);
        CHECK(finals[0] == 1.0);
        CHECK(finals[1] == 1.0);
        CHECK(finals[2] == 1.0);
        CHECK(finals[3] == 1.0);
        lane_anim_stop_all();
    }

    /* spring: converge al target */
    {
        spr_done = 0;
        spr_val = 0;
        lane_spring_opts so;
        memset(&so, 0, sizeof so);
        so.tension = 300;
        so.friction = 30;
        lane_anim *a = lane_anim_spring(0.0, 10.0, &so, spr_apply, &spr_val,
                                        spr_done_cb, NULL);
        CHECK(a != NULL);
        for (int i = 0; i < 60 && !spr_done; i++) {
            usleep(20 * 1000);
            lane_anim_pump(now_ms());
        }
        CHECK(spr_done == 1);
        CHECK(fabs(spr_val - 10.0) < 0.1);
        lane_anim_stop_all();
    }

    /* timer del server (si hay display) */
    {
        lane_server *s = lane_server_open(NULL);
        if (s) {
            done_calls = 0;
            lane_anim_init(s, 60);
            /* ventana dummy: exit_on_empty corta el loop sin ventanas */
            lane_win_opts wo;
            memset(&wo, 0, sizeof wo);
            wo.kind = LANE_WIN_MENU;
            wo.w = 10;
            wo.h = 10;
            lane_win *dummy = lane_win_new(s, &wo);
            CHECK(dummy != NULL);
            lane_anim *a = lane_anim_tween(0.0, 1.0, 60, LANE_EASE_LINEAR,
                                           apply_val, NULL, done_cb, NULL);
            CHECK(a != NULL);
            lane_server_add_timer(s, 250, 1, stop_server_cb, NULL);
            lane_server_run(s);
            CHECK(done_calls == 1);
            lane_anim_stop_all();
            lane_server_free(s);
            lane_anim_init(NULL, 60);
        } else {
            printf("test_anim: sin display X, salto parte timer\n");
        }
    }

    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
