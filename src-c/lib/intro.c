/* intro.c: animaciones de entrada para widgets animables
 * (widgets/intro.lua). El C no tiene duck-typing: cada widget
 * animable registra base->anim_kind + base->anim_target en su
 * constructor y intro opera sobre el struct concreto. */

#include "lane/intro.h"
#include "lane/anim.h"
#include "lane/barrow.h"
#include "lane/dualspark.h"
#include "lane/kv.h"

#include <stdlib.h>

static int intro_enabled = 1;

void lane_intro_set_enabled(int enabled)
{
    intro_enabled = enabled;
}

int lane_intro_enabled(void)
{
    return intro_enabled;
}

/* ── handles ─────────────────────────────────────────────────────── */

static void push_handle(lane_widget *w, lane_anim *h)
{
    if (!h) return;
    if (w->nintro_handles >= LANE_INTRO_MAX_HANDLES) {
        lane_anim_cancel(h);
        return;
    }
    w->intro_handles[w->nintro_handles++] = h;
}

static void clear_handles(lane_widget *w, void *ud)
{
    (void)ud;
    for (int i = 0; i < w->nintro_handles; i++) {
        lane_anim *h = w->intro_handles[i];
        if (h) lane_anim_cancel(h);
        w->intro_handles[i] = NULL;
    }
    w->nintro_handles = 0;
}

/* ── recorrido ───────────────────────────────────────────────────── */

typedef void (*lane_walk_fn)(lane_widget *w, void *ud);

static void walk(lane_widget *w, lane_walk_fn fn, void *ud)
{
    if (!w) return;
    fn(w, ud);
    for (int i = 0; i < w->nchildren; i++)
        walk(w->children[i], fn, ud);
}

/* ── cancel ──────────────────────────────────────────────────────── */

void lane_intro_cancel(lane_widget *root)
{
    if (!root) return;
    walk(root, clear_handles, NULL);
}

/* ── reset ───────────────────────────────────────────────────────── */

static void reset_widget(lane_widget *w, void *ud)
{
    (void)ud;
    switch (w->anim_kind) {
    case LANE_ANIM_KIND_DUALSPARK: {
        lane_dualspark *ds = w->anim_target;
        if (!ds) break;
        ds->alpha = 0;
        ds->reveal = 0;
        w->intro_pending = 1;
        break;
    }
    case LANE_ANIM_KIND_BARROW: {
        lane_barrow *b = w->anim_target;
        if (!b) break;
        for (int i = 0; i < b->nrows; i++) b->rows[i].reveal = 0;
        break;
    }
    case LANE_ANIM_KIND_KV: {
        lane_kv *kv = w->anim_target;
        if (kv) lane_kv_set_alpha(kv, 0);
        break;
    }
    default:
        break;
    }
}

void lane_intro_reset(lane_widget *root)
{
    if (!intro_enabled || !lane_anim_is_ready()) return;
    walk(root, reset_widget, NULL);
}

/* ── play ────────────────────────────────────────────────────────── */

static void ds_alpha_apply(double eased, double raw, void *ud)
{
    (void)raw;
    lane_dualspark *ds = ud;
    ds->alpha = eased;
}

static void ds_reveal_apply(double eased, double raw, void *ud)
{
    (void)raw;
    lane_dualspark *ds = ud;
    ds->reveal = eased;
}

static void barrow_stagger_apply(double eased, double raw, void *ud)
{
    lane_barrow *b = ud;
    int idx = (int)(raw + 0.5);
    if (idx >= 0 && idx < b->nrows) b->rows[idx].reveal = eased;
}

static void kv_alpha_apply(double eased, double raw, void *ud)
{
    (void)raw;
    lane_kv_set_alpha(ud, eased);
}

static void play_widget(lane_widget *w, void *ud)
{
    (void)ud;
    switch (w->anim_kind) {
    case LANE_ANIM_KIND_DUALSPARK: {
        lane_dualspark *ds = w->anim_target;
        if (!ds) break;
        if (lane_history_count(&ds->history_a) < 2 &&
            lane_history_count(&ds->history_b) < 2)
            break;
        w->intro_pending = 0;
        push_handle(w, lane_anim_tween(0, 1, 600, LANE_EASE_OUT_QUAD,
                                       ds_alpha_apply, ds, NULL, NULL));
        push_handle(w, lane_anim_tween(0, 1, 900, LANE_EASE_OUT_CUBIC,
                                       ds_reveal_apply, ds, NULL, NULL));
        break;
    }
    case LANE_ANIM_KIND_BARROW: {
        lane_barrow *b = w->anim_target;
        if (!b || b->nrows <= 0) break;
        for (int i = 0; i < b->nrows; i++) b->rows[i].reveal = 0;
        double from[64], to[64];
        int n = b->nrows < 64 ? b->nrows : 64;
        for (int i = 0; i < n; i++) {
            from[i] = 0;
            to[i] = 1;
        }
        push_handle(w, lane_anim_stagger(
            n, from, to, 450, 35, LANE_EASE_OUT_CUBIC,
            barrow_stagger_apply, b, NULL, NULL));
        break;
    }
    case LANE_ANIM_KIND_KV: {
        lane_kv *kv = w->anim_target;
        if (!kv) break;
        push_handle(w, lane_anim_custom(500, LANE_EASE_OUT_QUAD,
                                        kv_alpha_apply, kv, NULL, NULL));
        break;
    }
    default:
        break;
    }
}

void lane_intro_play(lane_widget *root)
{
    if (!intro_enabled || !lane_anim_is_ready()) return;
    walk(root, play_widget, NULL);
}
