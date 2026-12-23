#include "lane/anim.h"
#include "lane/log.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define LANE_ANIM_MAX 64
#define LANE_ANIM_DEFAULT_FPS 30

typedef enum {
    ANIM_TWEEN = 0,
    ANIM_SPRING,
    ANIM_EXT
} anim_kind;

struct lane_anim {
    int used;
    int done;
    anim_kind kind;

    long long start_ms;
    int duration_ms;
    lane_ease_kind easing;

    double pos, vel, target;
    double tension, friction;

    lane_anim_apply_fn apply;
    void *apply_ud;
    lane_anim_done_fn on_done;
    void *done_ud;

    void *ext_state;
    void (*ext_cancel)(void *state);
};

static lane_server *srv;
static lane_anim pool[LANE_ANIM_MAX];
static int timer_id = -1;
static int fps = LANE_ANIM_DEFAULT_FPS;
static int frame_ms = 1000 / LANE_ANIM_DEFAULT_FPS;
static lane_anim_gate_fn gate_fn;
static void *gate_ud;
static int pump_inside;

static long long anim_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int gated(const char *effect)
{
    if (!gate_fn) return 1;
    return gate_fn(effect, gate_ud) ? 1 : 0;
}

static void anim_timer_cb(lane_server *s, void *ud)
{
    (void)s;
    (void)ud;
    lane_anim_pump(anim_now_ms());
}

static void frame_ms_update(void)
{
    frame_ms = 1000 / (fps > 0 ? fps : LANE_ANIM_DEFAULT_FPS);
    if (frame_ms < 1) frame_ms = 1;
}

void lane_anim_init(lane_server *s, int nfps)
{
    srv = s;
    fps = nfps > 0 ? nfps : LANE_ANIM_DEFAULT_FPS;
    frame_ms_update();
}

void lane_anim_set_gate(lane_anim_gate_fn gate, void *ud)
{
    gate_fn = gate;
    gate_ud = ud;
}

int lane_anim_count(void)
{
    int n = 0;
    for (int i = 0; i < LANE_ANIM_MAX; i++)
        if (pool[i].used && !pool[i].done) n++;
    return n;
}

int lane_anim_is_ready(void)
{
    return 1;
}

int lane_anim_fps(void)
{
    return fps;
}

void lane_anim_set_fps(int n)
{
    fps = n > 0 ? n : LANE_ANIM_DEFAULT_FPS;
    frame_ms_update();
    if (timer_id >= 0 && srv) {
        lane_server_del_timer(srv, timer_id);
        timer_id = -1;
    }
    if (lane_anim_count() > 0 && srv && timer_id < 0) {
        timer_id = lane_server_add_timer(srv, frame_ms, 0, anim_timer_cb,
                                         NULL);
    }
}

double lane_ease(lane_ease_kind k, double t)
{
    switch (k) {
    case LANE_EASE_LINEAR: return t;
    case LANE_EASE_IN_QUAD: return t * t;
    case LANE_EASE_OUT_QUAD: return 1.0 - (1.0 - t) * (1.0 - t);
    case LANE_EASE_IN_OUT_QUAD:
        if (t < 0.5) return 2.0 * t * t;
        return 1.0 - (-2.0 * t + 2.0) * (-2.0 * t + 2.0) / 2.0;
    case LANE_EASE_IN_CUBIC: return t * t * t;
    case LANE_EASE_OUT_CUBIC: return 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);
    case LANE_EASE_IN_OUT_CUBIC:
        if (t < 0.5) return 4.0 * t * t * t;
        return 1.0 - (-2.0 * t + 2.0) * (-2.0 * t + 2.0) *
                         (-2.0 * t + 2.0) / 2.0;
    case LANE_EASE_IN_QUART: return t * t * t * t;
    case LANE_EASE_OUT_QUART:
        return 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t) * (1.0 - t);
    case LANE_EASE_IN_OUT_QUART:
        if (t < 0.5) return 8.0 * t * t * t * t;
        return 1.0 - (-2.0 * t + 2.0) * (-2.0 * t + 2.0) *
                         (-2.0 * t + 2.0) * (-2.0 * t + 2.0) / 2.0;
    case LANE_EASE_IN_EXPO:
        if (t == 0) return 0;
        return pow(2.0, 10.0 * t - 10.0);
    case LANE_EASE_OUT_EXPO:
        if (t == 1) return 1;
        return 1.0 - pow(2.0, -10.0 * t);
    case LANE_EASE_IN_OUT_EXPO:
        if (t == 0) return 0;
        if (t == 1) return 1;
        if (t < 0.5) return pow(2.0, 20.0 * t - 10.0) / 2.0;
        return (2.0 - pow(2.0, -20.0 * t + 10.0)) / 2.0;
    case LANE_EASE_OUT_BACK: {
        const double c1 = 1.70158, c3 = 2.70158;
        return 1.0 + c3 * (t - 1.0) * (t - 1.0) * (t - 1.0) +
               c1 * (t - 1.0) * (t - 1.0);
    }
    case LANE_EASE_IN_BACK: {
        const double c1 = 1.70158, c3 = 2.70158;
        return c3 * t * t * t - c1 * t * t;
    }
    case LANE_EASE_OUT_ELASTIC: {
        if (t == 0) return 0;
        if (t == 1) return 1;
        const double c4 = (2.0 * M_PI) / 3.0;
        return pow(2.0, -10.0 * t) * sin((t * 10.0 - 0.75) * c4) + 1.0;
    }
    case LANE_EASE_OUT_BOUNCE: {
        const double n1 = 7.5625, d1 = 2.75;
        if (t < 1.0 / d1) return n1 * t * t;
        if (t < 2.0 / d1) {
            t -= 1.5 / d1;
            return n1 * t * t + 0.75;
        }
        if (t < 2.5 / d1) {
            t -= 2.25 / d1;
            return n1 * t * t + 0.9375;
        }
        t -= 2.625 / d1;
        return n1 * t * t + 0.984375;
    }
    default: return t;
    }
}

static lane_anim *anim_alloc(void)
{
    for (int i = 0; i < LANE_ANIM_MAX; i++) {
        if (!pool[i].used) {
            memset(&pool[i], 0, sizeof pool[i]);
            pool[i].used = 1;
            return &pool[i];
        }
    }
    return NULL;
}

static void ensure_timer(void)
{
    if (!srv || timer_id >= 0) return;
    timer_id = lane_server_add_timer(srv, frame_ms, 0, anim_timer_cb, NULL);
}

static void stop_timer(void)
{
    if (timer_id >= 0 && srv) {
        lane_server_del_timer(srv, timer_id);
        timer_id = -1;
    }
}

static void anim_finish(lane_anim *a)
{
    if (a->done) return;
    a->done = 1;
    if (a->on_done) a->on_done(a->done_ud);
}

void lane_anim_pump(long long now_ms)
{
    if (pump_inside) return;
    pump_inside = 1;
    int any = 0;
    for (int i = 0; i < LANE_ANIM_MAX; i++) {
        lane_anim *a = &pool[i];
        if (!a->used || a->done || a->kind == ANIM_EXT) continue;
        any = 1;
        if (a->kind == ANIM_SPRING) {
            double dt = frame_ms / 1000.0;
            double dx = a->target - a->pos;
            double accel = a->tension * dx - a->friction * a->vel;
            a->vel += accel * dt;
            a->pos += a->vel * dt;
            if (a->apply) a->apply(a->pos, a->pos, a->apply_ud);
            if (fabs(dx) < 0.001 && fabs(a->vel) < 0.001) {
                if (a->apply) a->apply(a->target, a->target, a->apply_ud);
                anim_finish(a);
            }
        } else {
            double t = a->duration_ms > 0
                           ? (double)(now_ms - a->start_ms) /
                                 (double)a->duration_ms
                           : 1.0;
            if (t < 0.0) continue; /* stagger: aun no arranca */
            if (t > 1.0) t = 1.0;
            double eased = lane_ease(a->easing, t);
            if (a->apply) a->apply(eased, t, a->apply_ud);
            if (t >= 1.0) anim_finish(a);
        }
    }
    if (!any) stop_timer();
    pump_inside = 0;
}

static lane_anim *anim_push(anim_kind kind, int duration_ms,
                            lane_ease_kind easing, lane_anim_apply_fn apply,
                            void *apply_ud, lane_anim_done_fn on_done,
                            void *done_ud)
{
    lane_anim *a = anim_alloc();
    if (!a) {
        if (apply) apply(1.0, 1.0, apply_ud);
        if (on_done) on_done(done_ud);
        return NULL;
    }
    a->kind = kind;
    a->start_ms = anim_now_ms();
    a->duration_ms = duration_ms;
    a->easing = easing;
    a->apply = apply;
    a->apply_ud = apply_ud;
    a->on_done = on_done;
    a->done_ud = done_ud;
    ensure_timer();
    return a;
}

lane_anim *lane_anim_tween(double from, double to, int duration_ms,
                           lane_ease_kind easing, lane_anim_apply_fn apply,
                           void *apply_ud, lane_anim_done_fn on_done,
                           void *done_ud)
{
    (void)from;
    if (apply && !gated("tween")) {
        apply(1.0, 1.0, apply_ud);
        if (on_done) on_done(done_ud);
        return NULL;
    }
    lane_anim *a = anim_push(ANIM_TWEEN, duration_ms, easing, apply,
                             apply_ud, on_done, done_ud);
    if (!a) return NULL;
    a->pos = from;
    a->target = to;
    return a;
}

typedef struct rgb_anim_state {
    lane_color from, to;
    lane_anim_color_fn apply;
    void *apply_ud;
    lane_anim_done_fn on_done;
    void *done_ud;
    lane_anim *handle;
} rgb_anim_state;

static void rgb_anim_cleanup(rgb_anim_state *st, int call_done)
{
    if (!st) return;
    if (call_done && st->on_done) st->on_done(st->done_ud);
    free(st);
}

static void rgb_anim_ext_cancel(void *p)
{
    rgb_anim_state *st = p;
    if (!st) return;
    if (st->handle) {
        st->handle->done = 1;
        st->handle->on_done = NULL;
        st->handle->ext_cancel = NULL;
        st->handle->ext_state = NULL;
        st->handle = NULL;
    }
    rgb_anim_cleanup(st, 0);
}

static void rgb_anim_apply(double eased, double raw, void *ud)
{
    (void)raw;
    rgb_anim_state *st = ud;
    if (!st) return;
    lane_color c;
    c.r = st->from.r + (st->to.r - st->from.r) * eased;
    c.g = st->from.g + (st->to.g - st->from.g) * eased;
    c.b = st->from.b + (st->to.b - st->from.b) * eased;
    c.a = st->from.a;
    if (st->apply) st->apply(c, st->apply_ud);
}

static void rgb_anim_done(void *ud)
{
    rgb_anim_cleanup(ud, 1);
}

lane_anim *lane_anim_tween_rgb(lane_color from, lane_color to,
                               int duration_ms, lane_ease_kind easing,
                               lane_anim_color_fn apply, void *apply_ud,
                               lane_anim_done_fn on_done, void *done_ud)
{
    if (!gated("tween")) {
        lane_color c = to;
        c.a = from.a;
        if (apply) apply(c, apply_ud);
        if (on_done) on_done(done_ud);
        return NULL;
    }

    lane_anim *a = anim_alloc();
    if (!a) {
        lane_color c = to;
        c.a = from.a;
        if (apply) apply(c, apply_ud);
        if (on_done) on_done(done_ud);
        return NULL;
    }
    rgb_anim_state *st = calloc(1, sizeof *st);
    if (!st) {
        a->used = 0;
        lane_color c = to;
        c.a = from.a;
        if (apply) apply(c, apply_ud);
        if (on_done) on_done(done_ud);
        return NULL;
    }
    st->from = from;
    st->to = to;
    st->apply = apply;
    st->apply_ud = apply_ud;
    st->on_done = on_done;
    st->done_ud = done_ud;
    st->handle = a;

    a->kind = ANIM_TWEEN;
    a->start_ms = anim_now_ms();
    a->duration_ms = duration_ms;
    a->easing = easing;
    a->apply = rgb_anim_apply;
    a->apply_ud = st;
    a->on_done = rgb_anim_done;
    a->done_ud = st;
    a->ext_state = st;
    a->ext_cancel = rgb_anim_ext_cancel;
    ensure_timer();
    return a;
}

lane_anim *lane_anim_custom(int duration_ms, lane_ease_kind easing,
                            lane_anim_apply_fn apply, void *apply_ud,
                            lane_anim_done_fn on_done, void *done_ud)
{
    if (apply && !gated("tween")) {
        apply(1.0, 1.0, apply_ud);
        if (on_done) on_done(done_ud);
        return NULL;
    }
    return anim_push(ANIM_TWEEN, duration_ms, easing, apply, apply_ud,
                     on_done, done_ud);
}

lane_anim *lane_anim_spring(double from, double target,
                            const lane_spring_opts *opts,
                            lane_anim_apply_fn apply, void *apply_ud,
                            lane_anim_done_fn on_done, void *done_ud)
{
    if (apply && !gated("spring")) {
        apply(target, target, apply_ud);
        if (on_done) on_done(done_ud);
        return NULL;
    }
    lane_anim *a = anim_push(ANIM_SPRING, 0, LANE_EASE_LINEAR, apply,
                             apply_ud, on_done, done_ud);
    if (!a) return NULL;
    a->pos = from;
    a->target = target;
    a->vel = opts ? opts->velocity : 0;
    a->tension = opts && opts->tension > 0 ? opts->tension : 200.0;
    a->friction = opts && opts->friction > 0 ? opts->friction : 20.0;
    return a;
}

lane_anim *lane_anim_delay(int ms, lane_anim_done_fn on_done, void *ud)
{
    if (on_done && !gated("delay")) {
        on_done(ud);
        return NULL;
    }
    lane_anim *a = anim_push(ANIM_TWEEN, ms, LANE_EASE_LINEAR, NULL, NULL,
                             on_done, ud);
    return a;
}

/* ---- loop ---- */

typedef struct {
    double from, to;
    int duration_ms;
    lane_ease_kind easing;
    lane_loop_mode mode;
    lane_anim_apply_fn apply;
    void *apply_ud;
    lane_anim_done_fn on_cycle;
    void *cycle_ud;
    lane_anim *inner;
    int phase;
    int cancelled;
    lane_anim *handle;
} loop_state;

static void loop_step(loop_state *st);

static void loop_cycle_cb(void *ud)
{
    loop_state *st = ud;
    if (st->cancelled) return;
    if (st->on_cycle) st->on_cycle(st->cycle_ud);
    if (st->mode == LANE_ANIM_LOOP_PING_PONG) st->phase = 3 - st->phase;
    loop_step(st);
}

static void loop_apply(double eased, double raw, void *ud)
{
    loop_state *st = ud;
    double a, b;
    if (st->mode == LANE_ANIM_LOOP_PING_PONG && st->phase == 2) {
        a = st->to;
        b = st->from;
    } else {
        a = st->from;
        b = st->to;
    }
    (void)raw;
    if (st->apply) st->apply(a + (b - a) * eased, eased, st->apply_ud);
}

static void loop_step(loop_state *st)
{
    if (st->cancelled) return;
    st->inner = lane_anim_tween(st->from, st->to, st->duration_ms,
                                st->easing, loop_apply, st, loop_cycle_cb,
                                st);
    if (!st->inner) st->cancelled = 1; /* gated off o pool lleno */
}

static void loop_ext_cancel(void *p)
{
    loop_state *st = p;
    st->cancelled = 1;
    if (st->inner) {
        lane_anim_cancel(st->inner);
        st->inner = NULL;
    }
    free(st);
}

lane_anim *lane_anim_loop(double from, double to, int duration_ms,
                          lane_ease_kind easing, lane_loop_mode mode,
                          lane_anim_apply_fn apply, void *apply_ud,
                          lane_anim_done_fn on_cycle, void *cycle_ud)
{
    if (apply && !gated("tween")) {
        apply(to, 1.0, apply_ud);
        if (on_cycle) on_cycle(cycle_ud);
        return NULL;
    }
    loop_state *st = calloc(1, sizeof *st);
    if (!st) return NULL;
    st->from = from;
    st->to = to;
    st->duration_ms = duration_ms;
    st->easing = easing;
    st->mode = mode;
    st->apply = apply;
    st->apply_ud = apply_ud;
    st->on_cycle = on_cycle;
    st->cycle_ud = cycle_ud;
    st->phase = 1;

    lane_anim *h = anim_alloc();
    if (!h) {
        free(st);
        return NULL;
    }
    h->kind = ANIM_EXT;
    h->ext_state = st;
    h->ext_cancel = loop_ext_cancel;
    st->handle = h;
    ensure_timer();
    loop_step(st);
    return h;
}

/* ---- sequence ---- */

typedef struct {
    lane_anim_step *steps;
    int nsteps;
    int i;
    lane_anim_done_fn on_done;
    void *ud;
    lane_anim *inner;
    lane_anim *self;
} seq_state;

static void seq_next(seq_state *st);

static void seq_done_cb(void *ud)
{
    seq_next(ud);
}

static void seq_apply_adapter(double eased, double raw, void *ud)
{
    seq_state *st = ud;
    if (st->i < 1 || st->i > st->nsteps) return;
    const lane_anim_step *s = &st->steps[st->i - 1];
    if (s->apply) s->apply(eased, raw, s->apply_ud);
}

static void seq_next(seq_state *st)
{
    if (st->i >= st->nsteps) {
        if (st->on_done) st->on_done(st->ud);
        if (st->self) {
            st->self->done = 1;
            st->self->on_done = NULL;
            st->self->ext_state = NULL;
            st->self->ext_cancel = NULL;
        }
        free(st->steps);
        free(st);
        return;
    }
    lane_anim_step s = st->steps[st->i];
    st->i++;
    switch (s.kind) {
    case LANE_STEP_TWEEN:
        st->inner = lane_anim_tween(s.from, s.to, s.duration_ms, s.easing,
                                    seq_apply_adapter, st, seq_done_cb, st);
        break;
    case LANE_STEP_CUSTOM:
        st->inner = lane_anim_custom(s.duration_ms, s.easing,
                                     seq_apply_adapter, st, seq_done_cb, st);
        break;
    case LANE_STEP_SPRING:
        st->inner = lane_anim_spring(s.from, s.to, &s.spring,
                                     seq_apply_adapter, st, seq_done_cb, st);
        break;
    case LANE_STEP_DELAY:
        st->inner = lane_anim_delay(s.duration_ms, seq_done_cb, st);
        break;
    case LANE_STEP_FN:
    default:
        if (s.fn) s.fn(s.fn_ud);
        seq_next(st);
        break;
    }
}

static void seq_ext_cancel(void *p)
{
    seq_state *st = p;
    if (st->inner) {
        lane_anim_cancel(st->inner);
        st->inner = NULL;
    }
    free(st->steps);
    free(st);
}

lane_anim *lane_anim_sequence(const lane_anim_step *steps, int nsteps,
                              lane_anim_done_fn on_done, void *ud)
{
    seq_state *st = calloc(1, sizeof *st);
    if (!st) return NULL;
    st->steps = calloc((size_t)(nsteps > 0 ? nsteps : 1),
                       sizeof(lane_anim_step));
    if (!st->steps) {
        free(st);
        return NULL;
    }
    if (nsteps > 0)
        memcpy(st->steps, steps, (size_t)nsteps * sizeof(lane_anim_step));
    st->nsteps = nsteps;
    st->i = 0;
    st->on_done = on_done;
    st->ud = ud;

    lane_anim *h = anim_alloc();
    if (!h) {
        free(st->steps);
        free(st);
        return NULL;
    }
    h->kind = ANIM_EXT;
    h->ext_state = st;
    h->ext_cancel = seq_ext_cancel;
    st->self = h;
    ensure_timer();
    seq_next(st);
    return h;
}

/* ---- stagger ---- */

typedef struct stagger_state stagger_state;

typedef struct {
    stagger_state *ss;
    int idx;
} stagger_item;

struct stagger_state {
    int n, arrived;
    double *from, *to;
    int duration_ms, stagger_ms;
    lane_ease_kind easing;
    lane_anim_apply_fn apply;
    void *apply_ud;
    lane_anim_done_fn on_done;
    void *done_ud;
    lane_anim **handles;
    stagger_item *its;
    lane_anim *self;
};

static void stagger_apply_adapter(double eased, double raw, void *ud)
{
    stagger_item *it = ud;
    stagger_state *st = it->ss;
    if (st->apply) st->apply(eased, (double)it->idx, st->apply_ud);
    (void)raw;
}

static void stagger_state_free(stagger_state *st)
{
    free(st->from);
    free(st->to);
    free(st->handles);
    free(st->its);
    free(st);
}

static void stagger_item_done(void *ud)
{
    stagger_item *it = ud;
    stagger_state *st = it->ss;
    if (!st) return;
    it->ss = NULL;
    st->arrived++;
    if (st->arrived >= st->n) {
        if (st->on_done) st->on_done(st->done_ud);
        if (st->self) {
            st->self->done = 1;
            st->self->on_done = NULL;
            st->self->ext_state = NULL;
            st->self->ext_cancel = NULL;
        }
        stagger_state_free(st);
        return;
    }
}

static void stagger_ext_cancel(void *p)
{
    stagger_state *st = p;
    for (int i = 0; i < st->n; i++) {
        if (st->handles[i]) lane_anim_cancel(st->handles[i]);
    }
    stagger_state_free(st);
}

lane_anim *lane_anim_stagger(int n, const double *from, const double *to,
                             int duration_ms, int stagger_ms,
                             lane_ease_kind easing, lane_anim_apply_fn apply,
                             void *apply_ud, lane_anim_done_fn on_done,
                             void *done_ud)
{
    if (n <= 0) return NULL;
    if (apply && !gated("tween")) {
        for (int i = 0; i < n; i++) apply(1.0, (double)i, apply_ud);
        if (on_done) on_done(done_ud);
        return NULL;
    }
    stagger_state *st = calloc(1, sizeof *st);
    if (!st) return NULL;
    st->n = n;
    st->from = malloc((size_t)n * sizeof(double));
    st->to = malloc((size_t)n * sizeof(double));
    st->handles = calloc((size_t)n, sizeof(lane_anim *));
    st->its = calloc((size_t)n, sizeof(stagger_item));
    if (!st->from || !st->to || !st->handles || !st->its) {
        free(st->from);
        free(st->to);
        free(st->handles);
        free(st->its);
        free(st);
        return NULL;
    }
    memcpy(st->from, from, (size_t)n * sizeof(double));
    memcpy(st->to, to, (size_t)n * sizeof(double));
    st->duration_ms = duration_ms;
    st->stagger_ms = stagger_ms > 0 ? stagger_ms : 0;
    st->easing = easing;
    st->apply = apply;
    st->apply_ud = apply_ud;
    st->on_done = on_done;
    st->done_ud = done_ud;

    lane_anim *h = anim_alloc();
    if (!h) {
        stagger_state_free(st);
        return NULL;
    }
    h->kind = ANIM_EXT;
    h->ext_state = st;
    h->ext_cancel = stagger_ext_cancel;
    st->self = h;

    long long now = anim_now_ms();
    for (int i = 0; i < n; i++) {
        st->its[i].ss = st;
        st->its[i].idx = i;
        lane_anim *a = anim_push(ANIM_TWEEN, duration_ms, easing,
                                 stagger_apply_adapter, &st->its[i],
                                 stagger_item_done, &st->its[i]);
        if (!a) continue;
        /* stagger via start_ms en el futuro; pump saltea t<0 */
        a->start_ms = now + (long long)i * st->stagger_ms;
        a->target = st->to[i];
        st->handles[i] = a;
    }
    ensure_timer();
    return h;
}

/* ---- snapshot / crossfade ---- */

cairo_surface_t *lane_anim_snapshot(lane_widget *area, int w, int h)
{
    if (!area) return NULL;
    if (w <= 0) w = (int)area->w;
    if (h <= 0) h = (int)area->h;
    if (w <= 0 || h <= 0) return NULL;

    lane_draw d;
    if (lane_draw_init_image(&d, w, h) != 0) return NULL;
    cairo_translate(d.cr, -area->x, -area->y);
    lane_widget_render(area, &d);
    cairo_surface_flush(d.surface);
    cairo_surface_t *surface = d.surface;
    d.surface = NULL;
    lane_draw_finish(&d);
    return surface;
}

typedef struct crossfade_state {
    lane_win *window;
    cairo_surface_t *snap;
    lane_anim *handle;
    lane_anim_swap_fn swap;
    void *swap_ud;
    lane_anim_done_fn on_done;
    void *done_ud;
    double extra_x0, extra_y0, extra_x1, extra_y1;
    int cancelled;
} crossfade_state;

static crossfade_state *current_crossfade;

static void crossfade_cleanup(crossfade_state *st, int call_done)
{
    if (!st) return;
    if (current_crossfade == st) current_crossfade = NULL;
    if (st->window) lane_win_clear_overlay(st->window);
    if (st->snap) {
        cairo_surface_destroy(st->snap);
        st->snap = NULL;
    }
    if (call_done && st->on_done) st->on_done(st->done_ud);
    free(st);
}

static void crossfade_ext_cancel(void *p)
{
    crossfade_state *st = p;
    if (!st) return;
    if (st->handle) {
        st->handle->done = 1;
        st->handle->on_done = NULL;
        st->handle->ext_cancel = NULL;
        st->handle->ext_state = NULL;
        st->handle = NULL;
    }
    crossfade_cleanup(st, 0);
}

static void crossfade_apply(double eased, double raw, void *ud)
{
    (void)raw;
    crossfade_state *st = ud;
    if (!st || st->cancelled) return;
    lane_win_set_overlay_alpha(st->window, 1.0 - eased);
    if (st->extra_x1 > st->extra_x0 && st->extra_y1 > st->extra_y0)
        lane_win_add_damage(st->window, st->extra_x0, st->extra_y0,
                            st->extra_x1, st->extra_y1);
}

static void crossfade_done(void *ud)
{
    crossfade_state *st = ud;
    if (!st || st->cancelled) return;
    crossfade_cleanup(st, 1);
}

lane_anim *lane_anim_crossfade(lane_win *window, lane_widget *old_area,
                               lane_anim_swap_fn swap, void *swap_ud,
                               int duration_ms,
                               const lane_anim_crossfade_opts *opts)
{
    if (!window || !old_area) return NULL;
    if (!gated("crossfade")) {
        if (swap) swap(swap_ud);
        if (opts && opts->on_done) opts->on_done(opts->ud);
        return NULL;
    }

    if (current_crossfade) {
        lane_anim *prev = current_crossfade->handle;
        if (prev) lane_anim_cancel(prev);
        current_crossfade = NULL;
    }

    lane_anim *a = anim_alloc();
    if (!a) {
        if (swap) swap(swap_ud);
        if (opts && opts->on_done) opts->on_done(opts->ud);
        return NULL;
    }

    cairo_surface_t *snap = lane_anim_snapshot(old_area, 0, 0);
    if (!snap) {
        a->used = 0;
        if (swap) swap(swap_ud);
        if (opts && opts->on_done) opts->on_done(opts->ud);
        return NULL;
    }

    crossfade_state *st = calloc(1, sizeof *st);
    if (!st) {
        a->used = 0;
        cairo_surface_destroy(snap);
        if (swap) swap(swap_ud);
        if (opts && opts->on_done) opts->on_done(opts->ud);
        return NULL;
    }
    st->window = window;
    st->snap = snap;
    st->swap = swap;
    st->swap_ud = swap_ud;
    if (opts) {
        st->on_done = opts->on_done;
        st->done_ud = opts->ud;
        st->extra_x0 = opts->extra_x0;
        st->extra_y0 = opts->extra_y0;
        st->extra_x1 = opts->extra_x1;
        st->extra_y1 = opts->extra_y1;
    }

    lane_win_set_overlay(window, snap, old_area->x, old_area->y, 1.0);
    if (swap) swap(swap_ud);

    a->kind = ANIM_TWEEN;
    a->start_ms = anim_now_ms();
    a->duration_ms = duration_ms;
    a->easing = opts ? opts->easing : LANE_EASE_OUT_CUBIC;
    a->apply = crossfade_apply;
    a->apply_ud = st;
    a->on_done = crossfade_done;
    a->done_ud = st;
    a->ext_state = st;
    a->ext_cancel = crossfade_ext_cancel;
    st->handle = a;
    current_crossfade = st;
    ensure_timer();
    return a;
}

/* ---- cancel / stop ---- */

void lane_anim_cancel(lane_anim *a)
{
    if (!a || !a->used || a->done) return;
    if (a->ext_cancel) {
        void *state = a->ext_state;
        a->done = 1;
        a->on_done = NULL;
        a->ext_state = NULL;
        a->ext_cancel(state);
        return;
    }
    a->done = 1;
    a->on_done = NULL;
}

void lane_anim_stop_all(void)
{
    for (int i = 0; i < LANE_ANIM_MAX; i++) {
        lane_anim *a = &pool[i];
        if (!a->used || a->done) continue;
        if (a->ext_cancel) {
            void *state = a->ext_state;
            a->done = 1;
            a->on_done = NULL;
            a->ext_state = NULL;
            a->ext_cancel(state);
        } else {
            a->done = 1;
            a->on_done = NULL;
        }
    }
    stop_timer();
}
