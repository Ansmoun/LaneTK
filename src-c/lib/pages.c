#include "lane/pages.h"
#include "lane/window.h"

#include <stdlib.h>
#include <string.h>

static int stack_find(const lane_pages *st, const char *name)
{
    if (!st || !name) return -1;
    for (int i = 0; i < st->npages; i++)
        if (strcmp(st->pages[i].name, name) == 0) return i;
    return -1;
}

static void stack_sync_active(lane_pages *st)
{
    if (!st || !st->base) return;
    lane_widget *w = NULL;
    if (st->active >= 0 && st->active < st->npages)
        w = st->pages[st->active].widget;

    if (st->base->nchildren > 0) {
        lane_widget *old = st->base->children[0];
        if (old && old != w) old->parent = NULL;
    }
    if (!w) {
        st->base->nchildren = 0;
        return;
    }
    if (st->base->nchildren == 0) {
        lane_widget_add_child(st->base, w);
    } else {
        st->base->children[0] = w;
        w->parent = st->base;
        if (st->base->window) lane_widget_set_window(w, st->base->window);
    }
}

static void stack_layout_adapter(lane_widget *w, double x0, double y0,
                                 double x1, double y1)
{
    lane_pages *st = w->cud;
    if (st) lane_pages_layout(st, x0, y0, x1, y1);
}

static void stack_measure_adapter(const lane_widget *w, double minw,
                                  double minh, double maxw, double maxh,
                                  double *out_minw, double *out_minh,
                                  double *out_maxw, double *out_maxh)
{
    lane_pages *st = w->cud;
    if (st) lane_pages_ask_min_max(st, minw, minh, maxw, maxh,
                                   out_minw, out_minh, out_maxw, out_maxh);
}

lane_pages *lane_pages_new(void)
{
    lane_pages *st = calloc(1, sizeof *st);
    if (!st) return NULL;
    st->base = lane_widget_new(NULL);
    if (!st->base) {
        free(st);
        return NULL;
    }
    st->base->cud = st;
    st->base->layout = stack_layout_adapter;
    st->base->measure = stack_measure_adapter;
    st->active = -1;
    return st;
}

void lane_pages_free(lane_pages *st)
{
    if (!st) return;
    if (st->base) st->base->nchildren = 0;
    for (int i = 0; i < st->npages; i++) {
        free(st->pages[i].name);
        lane_widget_free(st->pages[i].widget);
    }
    free(st->pages);
    if (st->base) lane_widget_free(st->base);
    free(st);
}

int lane_pages_add(lane_pages *st, const char *name, lane_widget *widget)
{
    if (!st || !name || !widget || stack_find(st, name) >= 0) return -1;
    if (st->npages == st->cap) {
        int ncap = st->cap ? st->cap * 2 : 4;
        lane_pages_page *np = realloc(st->pages, (size_t)ncap * sizeof *np);
        if (!np) return -1;
        st->pages = np;
        st->cap = ncap;
    }
    int i = st->npages;
    st->pages[i].name = strdup(name);
    st->pages[i].widget = widget;
    if (!st->pages[i].name) return -1;
    st->npages++;
    widget->parent = st->base;
    if (st->base->window) lane_widget_set_window(widget, st->base->window);
    return 0;
}

int lane_pages_remove(lane_pages *st, const char *name)
{
    if (!st) return 0;
    int idx = stack_find(st, name);
    if (idx < 0) return 0;
    int was_active = idx == st->active;
    free(st->pages[idx].name);
    for (int i = idx; i < st->npages - 1; i++)
        st->pages[i] = st->pages[i + 1];
    st->npages--;
    if (st->npages == 0) {
        st->active = -1;
    } else if (was_active) {
        st->active = 0;
    } else if (idx < st->active) {
        st->active--;
    }
    stack_sync_active(st);
    if (was_active && st->base->window)
        lane_widget_invalidate_layout(st->base);
    return 1;
}

int lane_pages_set_active(lane_pages *st, const char *name)
{
    if (!st) return 0;
    int idx = stack_find(st, name);
    if (idx < 0) return 0;
    if (st->active == idx) return 1;
    st->active = idx;
    stack_sync_active(st);
    if (st->base->window) lane_widget_invalidate_layout(st->base);
    return 1;
}

const char *lane_pages_get_active(const lane_pages *st)
{
    if (!st || st->active < 0 || st->active >= st->npages) return NULL;
    return st->pages[st->active].name;
}

lane_widget *lane_pages_get(lane_pages *st, const char *name)
{
    int idx = stack_find(st, name);
    return idx >= 0 ? st->pages[idx].widget : NULL;
}

void lane_pages_ask_min_max(lane_pages *st, double minw, double minh,
                            double maxw, double maxh, double *out_minw,
                            double *out_minh, double *out_maxw,
                            double *out_maxh)
{
    if (!st) return;
    double cw = 0, ch = 0, mw = 0, mh = 0;
    for (int i = 0; i < st->npages; i++) {
        double pw, ph, pmw, pmh;
        lane_widget_ask_min_max(st->pages[i].widget, 0, 0, 0, 0,
                                &pw, &ph, &pmw, &pmh);
        if (pw > cw) cw = pw;
        if (ph > ch) ch = ph;
        if (pmw > mw) mw = pmw;
        if (pmh > mh) mh = pmh;
    }
    if (out_minw) *out_minw = minw + cw;
    if (out_minh) *out_minh = minh + ch;
    if (out_maxw) *out_maxw = maxw + mw;
    if (out_maxh) *out_maxh = maxh + mh;
}

void lane_pages_layout(lane_pages *st, double x0, double y0,
                       double x1, double y1)
{
    if (!st || !st->base) return;
    st->base->x = x0;
    st->base->y = y0;
    st->base->w = x1 - x0;
    st->base->h = y1 - y0;
    if (st->active >= 0 && st->active < st->npages)
        lane_widget_layout(st->pages[st->active].widget, x0, y0, x1, y1);
}
