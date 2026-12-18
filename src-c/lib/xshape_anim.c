#include "lane/xshape_anim.h"
#include "lane/log.h"

#include <math.h>
#include <stdlib.h>
#include <xcb/xcb.h>

#define XSHAPE_DEF_RADIUS 12
#define XSHAPE_DEF_MS 240
#define XSHAPE_DEF_STEPS 16

struct lane_xshape_anim {
    lane_server *s;
    lane_win *win;
    int w, h, radius, ms, steps;
    double current, target;
    int visible;
    int timer_id;
    int last_applied;
    int from_visible;
    double from;
    int step_i;
    void (*done)(void *ud);
    void *done_ud;
    int done_fired;
};

static int dx_at(const lane_xshape_anim *a, int y)
{
    int h = a->h, w = a->w;
    int r = a->radius;
    if (y < r) {
        double dy = (double)r - (double)y - 0.5;
        double sq = (double)r * r - dy * dy;
        if (sq > 0) {
            int dx = r - (int)(sqrt(sq) + 0.5);
            if (dx > 0) return dx;
        }
    } else if (y >= h - r) {
        double dy = (double)y - (double)(h - r) + 0.5;
        double sq = (double)r * r - dy * dy;
        if (sq > 0) {
            int dx = r - (int)(sqrt(sq) + 0.5);
            if (dx > 0) return dx;
        }
    }
    (void)w;
    return 0;
}

/* Rects de la parte visible (ultimas visible_h filas), esquinas
 * redondeadas. Devuelve cuantos escribio (cap suficiente). */
static int build_rounded_rects(const lane_xshape_anim *a, int visible_h,
                               xcb_rectangle_t *rects, int cap)
{
    int w = a->w, h = a->h;
    if (visible_h < 1) return 0;
    int y_start = h - visible_h;
    int n = 0;
    int prev_dx = -1, run_y0 = 0;
    for (int y = y_start; y < h; y++) {
        int dx = (y < a->radius || y >= h - a->radius) ? dx_at(a, y) : 0;
        if (dx != prev_dx) {
            if (prev_dx >= 0 && n < cap) {
                int rw = w - 2 * prev_dx;
                if (rw > 0) {
                    rects[n].x = (int16_t)prev_dx;
                    rects[n].y = (int16_t)run_y0;
                    rects[n].width = (uint16_t)rw;
                    rects[n].height = (uint16_t)(y - run_y0);
                    n++;
                }
            }
            prev_dx = dx;
            run_y0 = y;
        }
    }
    if (prev_dx >= 0 && n < cap) {
        int rw = w - 2 * prev_dx;
        if (rw > 0) {
            rects[n].x = (int16_t)prev_dx;
            rects[n].y = (int16_t)run_y0;
            rects[n].width = (uint16_t)rw;
            rects[n].height = (uint16_t)(h - run_y0);
            n++;
        }
    }
    return n;
}

static void apply(lane_xshape_anim *a, int visible_h, int input_too)
{
    if (!a->win) return;
    if (a->last_applied == visible_h && !input_too) return;
    a->last_applied = visible_h;
    int cap = 2 * a->radius + 4;
    xcb_rectangle_t *rects = malloc((size_t)cap * sizeof *rects);
    if (!rects) return;
    int n = build_rounded_rects(a, visible_h, rects, cap);
    lane_win_shape_rectangles(a->win, 0 /* bounding */, rects, n);
    if (input_too) lane_win_shape_rectangles(a->win, 2 /* input */, rects, n);
    free(rects);
    xcb_flush(lane_server_conn(a->s));
}

static void fire_done(lane_xshape_anim *a)
{
    if (a->done && !a->done_fired) {
        a->done_fired = 1;
        a->done(a->done_ud);
    }
    a->done = NULL;
    a->done_ud = NULL;
}

static void anim_timer_cb(lane_server *s, void *ud)
{
    lane_xshape_anim *a = ud;
    (void)s;
    a->step_i++;
    double t = (double)a->step_i / (double)a->steps;
    if (t > 1.0) t = 1.0;
    double e = t * t * (3.0 - 2.0 * t);
    a->current = a->from + (a->target - a->from) * e;
    int vis = (int)(a->current * a->h + 0.5);
    apply(a, vis, a->step_i >= a->steps);
    if (a->step_i >= a->steps) {
        a->timer_id = 0;
        a->current = a->target;
        a->visible = a->target >= 1.0;
        fire_done(a);
    }
}

static void animate(lane_xshape_anim *a, double to, void (*done)(void *ud),
                    void *ud)
{
    if (a->target == to && a->current == to) {
        if (done) done(ud);
        return;
    }
    if (a->timer_id) {
        lane_server_del_timer(a->s, a->timer_id);
        a->timer_id = 0;
    }
    a->from = a->current;
    a->target = to;
    a->step_i = 0;
    a->done = done;
    a->done_ud = ud;
    a->done_fired = 0;
    int step_ms = a->ms / a->steps;
    if (step_ms < 1) step_ms = 1;
    a->timer_id = lane_server_add_timer(a->s, step_ms, 0, anim_timer_cb, a);
}

lane_xshape_anim *lane_xshape_anim_attach(lane_server *s, lane_win *win,
                                          int w, int h, int radius, int ms,
                                          int steps)
{
    if (!s || !win || w < 1 || h < 1) return NULL;
    lane_xshape_anim *a = calloc(1, sizeof *a);
    if (!a) return NULL;
    a->s = s;
    a->win = win;
    a->w = w;
    a->h = h;
    a->radius = radius < 0 ? XSHAPE_DEF_RADIUS : radius;
    if (a->radius > h / 2) a->radius = h / 2;
    if (a->radius > w / 2) a->radius = w / 2;
    a->ms = ms <= 0 ? XSHAPE_DEF_MS : ms;
    a->steps = steps <= 0 ? XSHAPE_DEF_STEPS : steps;
    a->last_applied = -1;
    a->timer_id = 0;
    lane_xshape_anim_reset(a);
    return a;
}

void lane_xshape_anim_free(lane_xshape_anim *a)
{
    if (!a) return;
    if (a->timer_id) lane_server_del_timer(a->s, a->timer_id);
    free(a);
}

void lane_xshape_anim_show(lane_xshape_anim *a, void (*done)(void *ud),
                           void *ud)
{
    if (!a) {
        if (done) done(ud);
        return;
    }
    animate(a, 1.0, done, ud);
}

void lane_xshape_anim_hide(lane_xshape_anim *a, void (*done)(void *ud),
                           void *ud)
{
    if (!a) {
        if (done) done(ud);
        return;
    }
    animate(a, 0.0, done, ud);
}

void lane_xshape_anim_snap(lane_xshape_anim *a, int to,
                           void (*done)(void *ud), void *ud)
{
    if (!a) {
        if (done) done(ud);
        return;
    }
    if (a->timer_id) {
        lane_server_del_timer(a->s, a->timer_id);
        a->timer_id = 0;
    }
    a->current = to;
    a->target = to;
    a->visible = to >= 1;
    a->last_applied = -1;
    apply(a, to >= 1 ? a->h : 0, 1);
    if (done) done(ud);
}

void lane_xshape_anim_reset(lane_xshape_anim *a)
{
    if (!a) return;
    a->current = 0;
    a->target = 0;
    a->visible = 0;
    a->last_applied = -1;
    apply(a, 0, 1);
}

int lane_xshape_anim_visible(const lane_xshape_anim *a)
{
    return a ? a->visible : 0;
}
