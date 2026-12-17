#include "lane/tabbedpanel.h"

#include <stdlib.h>
#include <string.h>

static lane_tabpage *tabbedpanel_find(lane_tabbedpanel *tp, const char *id)
{
    for (int i = 0; i < tp->npages; i++)
        if (strcmp(tp->pages[i]->id, id) == 0) return tp->pages[i];
    return NULL;
}

static void tabbedpanel_on_select(const char *id, void *ud)
{
    lane_tabbedpanel *tp = ud;
    lane_tabbedpanel_select(tp, id);
}

lane_tabbedpanel *lane_tabbedpanel_new(int compact_tabs)
{
    lane_tabbedpanel *tp = calloc(1, sizeof *tp);
    if (!tp) return NULL;
    tp->base = lane_widget_new(NULL);
    if (!tp->base) { free(tp); return NULL; }
    tp->base->cud = tp;
    tp->tabs = lane_tabsbar_new(compact_tabs);
    if (!tp->tabs) {
        tp->base->destroy = NULL;
        lane_widget_free(tp->base);
        free(tp);
        return NULL;
    }
    lane_tabsbar_set_select_cb(tp->tabs, tabbedpanel_on_select, tp);
    return tp;
}

void lane_tabbedpanel_free(lane_tabbedpanel *tp)
{
    if (!tp) return;
    for (int i = 0; i < tp->npages; i++) {
        lane_tabpage *pg = tp->pages[i];
        if (pg->started && tp->stop_cb)
            tp->stop_cb(pg->id, pg->widget, tp->ud);
        if (pg->widget) lane_widget_free(pg->widget);
        free(pg->id);
        free(pg);
    }
    free(tp->pages);
    lane_tabsbar_free(tp->tabs);
    if (tp->base) {
        tp->base->destroy = NULL;
        lane_widget_free(tp->base);
    }
    free(tp);
}

void lane_tabbedpanel_set_factory(lane_tabbedpanel *tp,
                                  lane_tabpage_factory factory, void *ud)
{
    if (!tp) return;
    tp->factory = factory;
    tp->ud = ud;
}

void lane_tabbedpanel_set_lifecycle(lane_tabbedpanel *tp,
                                    lane_tabpage_start start_cb,
                                    lane_tabpage_stop stop_cb, void *ud)
{
    if (!tp) return;
    tp->start_cb = start_cb;
    tp->stop_cb = stop_cb;
    tp->ud = ud;
}

int lane_tabbedpanel_add(lane_tabbedpanel *tp, const char *id,
                         const char *label, const char *icon_name,
                         lane_draw *d)
{
    if (!tp || !id || tabbedpanel_find(tp, id)) return -1;
    if (lane_tabsbar_add(tp->tabs, id, label, icon_name, d) != 0) return -1;
    if (tp->npages == tp->cap) {
        int ncap = tp->cap ? tp->cap * 2 : 8;
        lane_tabpage **np = realloc(tp->pages,
                                    (size_t)ncap * sizeof *np);
        if (!np) return -1;
        tp->pages = np;
        tp->cap = ncap;
    }
    lane_tabpage *pg = calloc(1, sizeof *pg);
    if (!pg) return -1;
    pg->id = strdup(id);
    if (!pg->id) { free(pg); return -1; }
    pg->widget = NULL;
    pg->started = 0;
    pg->visible = 0;
    tp->pages[tp->npages++] = pg;
    return 0;
}

int lane_tabbedpanel_count(const lane_tabbedpanel *tp)
{
    return tp ? tp->npages : 0;
}

static void tabbedpanel_ensure_page(lane_tabbedpanel *tp, lane_tabpage *pg)
{
    if (!pg->widget && tp->factory)
        pg->widget = tp->factory(pg->id, tp->ud);
}

static void tabbedpanel_stop_page(lane_tabbedpanel *tp, lane_tabpage *pg)
{
    if (pg->started && tp->stop_cb)
        tp->stop_cb(pg->id, pg->widget, tp->ud);
    pg->started = 0;
}

void lane_tabbedpanel_select(lane_tabbedpanel *tp, const char *id)
{
    if (!tp || !id) return;
    lane_tabpage *target = tabbedpanel_find(tp, id);
    if (!target) return;
    for (int i = 0; i < tp->npages; i++) {
        lane_tabpage *pg = tp->pages[i];
        int want = strcmp(pg->id, id) == 0;
        if (!want && pg->visible) {
            pg->visible = 0;
            tabbedpanel_stop_page(tp, pg);
        }
        pg->visible = want;
    }
    tabbedpanel_ensure_page(tp, target);
    if (target->visible && !target->started && tp->start_cb) {
        tp->start_cb(target->id, target->widget, tp->ud);
        target->started = 1;
    }
    lane_tabsbar_set_active(tp->tabs, id, NULL);
}

const char *lane_tabbedpanel_active(const lane_tabbedpanel *tp)
{
    return tp ? lane_tabsbar_active(tp->tabs) : NULL;
}

lane_widget *lane_tabbedpanel_page(lane_tabbedpanel *tp, const char *id)
{
    if (!tp || !id) return NULL;
    lane_tabpage *pg = tabbedpanel_find(tp, id);
    if (!pg) return NULL;
    tabbedpanel_ensure_page(tp, pg);
    return pg->widget;
}

void lane_tabbedpanel_layout(lane_tabbedpanel *tp, double x, double y,
                             double w, double h)
{
    if (!tp) return;
    double tabh = 0;
    for (int i = 0; i < tp->tabs->nitems; i++)
        if (tp->tabs->items[i].h > tabh) tabh = tp->tabs->items[i].h;
    if (tabh <= 0) tabh = 24;
    tp->base->x = x;
    tp->base->y = y;
    tp->base->w = w;
    tp->base->h = h;
    lane_tabsbar_layout(tp->tabs, x, y, w, tabh);
    for (int i = 0; i < tp->npages; i++) {
        lane_tabpage *pg = tp->pages[i];
        tabbedpanel_ensure_page(tp, pg);
        if (pg->widget) {
            pg->widget->x = x;
            pg->widget->y = y + tabh;
            pg->widget->w = w;
            pg->widget->h = h - tabh;
        }
    }
}

void lane_tabbedpanel_draw(lane_tabbedpanel *tp, lane_draw *d)
{
    if (!tp || !d) return;
    lane_tabsbar_draw(tp->tabs, d);
    for (int i = 0; i < tp->npages; i++) {
        lane_tabpage *pg = tp->pages[i];
        if (!pg->visible) continue;
        tabbedpanel_ensure_page(tp, pg);
        if (pg->widget && pg->widget->draw)
            pg->widget->draw(pg->widget, d);
    }
}

int lane_tabbedpanel_press(lane_tabbedpanel *tp, double x, double y,
                           int button)
{
    if (!tp) return 0;
    if (y < tp->tabs->base->y + tp->tabs->base->h)
        return lane_tabsbar_press(tp->tabs, x, y, button);
    for (int i = 0; i < tp->npages; i++) {
        lane_tabpage *pg = tp->pages[i];
        if (!pg->visible || !pg->widget) continue;
        lane_widget *pgw = pg->widget;
        if (x >= pgw->x && x < pgw->x + pgw->w &&
            y >= pgw->y && y < pgw->y + pgw->h) {
            if (pgw->on_click)
                pgw->on_click(pgw, x - pgw->x, y - pgw->y, pgw->ud);
            return 1;
        }
    }
    return 0;
}

void lane_tabbedpanel_hover(lane_tabbedpanel *tp, double x, double y)
{
    if (!tp) return;
    lane_tabsbar_hover(tp->tabs, x, y);
}

void lane_tabbedpanel_leave(lane_tabbedpanel *tp)
{
    if (!tp) return;
    lane_tabsbar_leave(tp->tabs);
}
