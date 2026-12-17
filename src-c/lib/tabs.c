#include "lane/tabs.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int id;
    char *name;
    char display[96];
    double tw;
    double w;
    double x;
    int is_active;
} ts_tab;

struct lane_tabstrip {
    lane_widget *base;
    char font_desc[64];
    double bar_h, pad_x, gap, close_size, plus_w, wheel_step;
    int max_name_chars;

    lane_color bg, tab, tab_active, fg, fg_active, close_hover;
    int has_bg, has_tab, has_tab_active;

    ts_tab *tabs;
    int ntabs, cap;
    int active_id;
    int hover_tab, close_hover_tab;
    double offset;

    lane_tab_cb on_select, on_close, on_new;
    void *ud;
};

lane_tabstrip *lane_tabstrip_new(const char *font_desc)
{
    lane_tabstrip *ts = calloc(1, sizeof *ts);
    if (!ts) return NULL;
    ts->base = lane_widget_new(NULL);
    if (!ts->base) { free(ts); return NULL; }
    snprintf(ts->font_desc, sizeof ts->font_desc, "%s",
             font_desc && *font_desc ? font_desc : "DejaVu Sans 11");
    ts->bar_h = 26;
    ts->pad_x = 10;
    ts->gap = 2;
    ts->close_size = 14;
    ts->plus_w = 30;
    ts->wheel_step = 30;
    ts->max_name_chars = 24;
    ts->hover_tab = -1;
    ts->close_hover_tab = -1;
    ts->base->w = 200;
    ts->base->h = 26;
    return ts;
}

static void ts_destroy(lane_widget *w) { (void)w; }

static void ts_layout_tabs_positions(lane_tabstrip *ts)
{
    double cx = 0;
    for (int i = 0; i < ts->ntabs; i++) {
        ts_tab *t = &ts->tabs[i];
        t->x = cx;
        cx += t->w + ts->gap;
    }
}

void lane_tabstrip_free(lane_tabstrip *ts)
{
    if (!ts) return;
    for (int i = 0; i < ts->ntabs; i++) free(ts->tabs[i].name);
    free(ts->tabs);
    ts->base->destroy = ts_destroy;
    lane_widget_free(ts->base);
    free(ts);
}

void lane_tabstrip_set_bar_h(lane_tabstrip *ts, double v)
{ if (ts && v > 4) ts->bar_h = v; }
void lane_tabstrip_set_pad_x(lane_tabstrip *ts, double v)
{ if (ts && v >= 0) ts->pad_x = v; }
void lane_tabstrip_set_gap(lane_tabstrip *ts, double v)
{ if (ts && v >= 0) ts->gap = v; }
void lane_tabstrip_set_close_size(lane_tabstrip *ts, double v)
{ if (ts && v > 0) ts->close_size = v; }
void lane_tabstrip_set_plus_w(lane_tabstrip *ts, double v)
{ if (ts && v >= 0) ts->plus_w = v; }
void lane_tabstrip_set_max_name_chars(lane_tabstrip *ts, int n)
{ if (ts && n > 2) ts->max_name_chars = n; }
void lane_tabstrip_set_wheel_step(lane_tabstrip *ts, double px)
{ if (ts && px > 0) ts->wheel_step = px; }

void lane_tabstrip_set_colors(lane_tabstrip *ts, lane_color bg,
                              lane_color tab, lane_color tab_active,
                              lane_color fg, lane_color fg_active,
                              lane_color close_hover)
{
    if (!ts) return;
    ts->bg = bg; ts->has_bg = 1;
    ts->tab = tab; ts->has_tab = 1;
    ts->tab_active = tab_active; ts->has_tab_active = 1;
    ts->fg = fg;
    ts->fg_active = fg_active;
    ts->close_hover = close_hover;
}

void lane_tabstrip_set_cbs(lane_tabstrip *ts, lane_tab_cb on_select,
                           lane_tab_cb on_close, lane_tab_cb on_new, void *ud)
{
    if (!ts) return;
    ts->on_select = on_select;
    ts->on_close = on_close;
    ts->on_new = on_new;
    ts->ud = ud;
}

void lane_tabstrip_set_view_size(lane_tabstrip *ts, double w, double h)
{
    if (!ts) return;
    if (w > 0) ts->base->w = w;
    if (h > 0) ts->base->h = h;
}

int lane_tabstrip_count(const lane_tabstrip *ts)
{
    return ts ? ts->ntabs : 0;
}

int lane_tabstrip_active(const lane_tabstrip *ts)
{
    return ts ? ts->active_id : -1;
}

void lane_tabstrip_set_active(lane_tabstrip *ts, int id)
{
    if (!ts) return;
    ts->active_id = id;
    for (int i = 0; i < ts->ntabs; i++)
        ts->tabs[i].is_active = (ts->tabs[i].id == id);
}

void lane_tabstrip_set_tabs(lane_tabstrip *ts, const int *ids,
                            const char *const *names, int n, int active_id)
{
    if (!ts || n < 0) return;
    for (int i = 0; i < ts->ntabs; i++) free(ts->tabs[i].name);
    if (n > ts->cap) {
        ts_tab *nt = realloc(ts->tabs, (size_t)n * sizeof *nt);
        if (!nt) { ts->ntabs = 0; return; }
        ts->tabs = nt;
        ts->cap = n;
    }
    ts->ntabs = n;
    for (int i = 0; i < n; i++) {
        ts_tab *t = &ts->tabs[i];
        memset(t, 0, sizeof *t);
        t->id = ids[i];
        t->name = strdup(names[i] ? names[i] : "");
        snprintf(t->display, sizeof t->display, "%s", t->name);
        if ((int)strlen(t->name) > ts->max_name_chars) {
            int keep = ts->max_name_chars - 1;
            if (keep < 1) keep = 1;
            if ((int)sizeof t->display > keep + 3) {
                memcpy(t->display, t->name, (size_t)keep);
                strcpy(t->display + keep, "…");
            }
        }
        t->is_active = (ids[i] == active_id);
        double est = 7.0 * (double)strlen(t->display);
        t->tw = est;
        t->w = ts->pad_x + est + 8 + ts->close_size + ts->pad_x;
        t->x = 0;
    }
    ts_layout_tabs_positions(ts);
    ts->active_id = active_id;
    ts->offset = 0;
}

double lane_tabstrip_content_width(const lane_tabstrip *ts)
{
    if (!ts) return 0;
    double w = ts->plus_w;
    for (int i = 0; i < ts->ntabs; i++)
        w += ts->tabs[i].w + ts->gap;
    return w;
}

double lane_tabstrip_offset(const lane_tabstrip *ts)
{
    return ts ? ts->offset : 0;
}

void lane_tabstrip_wheel(lane_tabstrip *ts, int direction)
{
    if (!ts) return;
    double cw = lane_tabstrip_content_width(ts);
    double max = cw - ts->base->w;
    if (max < 0) max = 0;
    ts->offset += (direction == 4 ? -ts->wheel_step : ts->wheel_step);
    if (ts->offset < 0) ts->offset = 0;
    if (ts->offset > max) ts->offset = max;
}

int lane_tabstrip_press(lane_tabstrip *ts, double local_x, double local_y,
                        int button)
{
    (void)local_y;
    if (!ts || button != 1) return 0;
    double cx = local_x + ts->offset;
    if (cx < ts->base->w - ts->plus_w - ts->pad_x + ts->offset &&
        local_x > ts->base->w - ts->plus_w - ts->pad_x) {
        if (ts->on_new) { ts->on_new(ts, 0, ts->ud); return 1; }
    }
    for (int i = 0; i < ts->ntabs; i++) {
        ts_tab *t = &ts->tabs[i];
        if (cx >= t->x && cx < t->x + t->w) {
            double close_x = t->x + t->w - ts->pad_x - ts->close_size;
            if (cx >= close_x) {
                if (ts->on_close) ts->on_close(ts, t->id, ts->ud);
            } else {
                if (ts->on_select) ts->on_select(ts, t->id, ts->ud);
            }
            return 1;
        }
    }
    if (cx >= lane_tabstrip_content_width(ts) - ts->plus_w &&
        ts->on_new) {
        ts->on_new(ts, 0, ts->ud);
        return 1;
    }
    return 0;
}

void lane_tabstrip_motion(lane_tabstrip *ts, double local_x, double local_y)
{
    if (!ts) return;
    (void)local_y;
    double cx = local_x + ts->offset;
    int hover = -1, chov = -1;
    for (int i = 0; i < ts->ntabs; i++) {
        ts_tab *t = &ts->tabs[i];
        if (cx >= t->x && cx < t->x + t->w) {
            hover = i;
            if (cx >= t->x + t->w - ts->pad_x - ts->close_size)
                chov = i;
            break;
        }
    }
    ts->hover_tab = hover;
    ts->close_hover_tab = chov;
}

void lane_tabstrip_leave(lane_tabstrip *ts)
{
    if (!ts) return;
    ts->hover_tab = -1;
    ts->close_hover_tab = -1;
}

static void ts_layout_tabs(lane_tabstrip *ts, lane_draw *d)
{
    for (int i = 0; i < ts->ntabs; i++) {
        ts_tab *t = &ts->tabs[i];
        double tw = 0;
        lane_draw_text_width(d, ts->font_desc, t->display, &tw);
        t->tw = tw;
        t->w = ts->pad_x + tw + 8 + ts->close_size + ts->pad_x;
    }
    ts_layout_tabs_positions(ts);
}
void lane_tabstrip_draw(lane_tabstrip *ts, lane_draw *d, double x, double y,
                        double w, double h)
{
    if (!ts || !d) return;
    lane_draw_rect(d, x, y, w, h, ts->has_bg ? ts->bg
                                             : lane_color_rgba(0, 0, 0, 0));
    ts_layout_tabs(ts, d);

    double cx = x - ts->offset;
    for (int i = 0; i < ts->ntabs; i++) {
        ts_tab *t = &ts->tabs[i];
        double tx = cx + t->x;
        if (tx + t->w < x || tx > x + w) continue;

        if (t->is_active) {
            lane_draw_rect(d, tx, y, t->w, h,
                           ts->has_tab_active ? ts->tab_active
                                              : lane_color_rgba(0.16, 0.16, 0.16, 1));
            lane_color accent = lane_color_rgba(0.56, 0.75, 0.49, 1);
            lane_draw_rect(d, tx, y + h - 2, t->w, 2, accent);
        } else if (i == ts->hover_tab) {
            lane_color hv = lane_color_rgba(0.24, 0.22, 0.21, 0.55);
            lane_draw_rect(d, tx, y, t->w, h, hv);
        }

        lane_color fg = t->is_active ? ts->fg_active
                                     : lane_color_rgba(0.5, 0.5, 0.5, 1);
        double lh = 0;
        lane_draw_text_extent(d, ts->font_desc, t->display, NULL, &lh);
        lane_draw_text(d, tx + ts->pad_x, y + (h - lh) / 2,
                       ts->font_desc, fg, t->display);

        if (i == ts->hover_tab || t->is_active) {
            double ccx = tx + t->w - ts->pad_x - ts->close_size / 2;
            double ccy = y + h / 2;
            if (i == ts->close_hover_tab) {
                lane_color red = lane_color_rgba(0.8, 0.14, 0.11, 0.3);
                lane_draw_rect(d, ccx - ts->close_size / 2,
                               ccy - ts->close_size / 2,
                               ts->close_size, ts->close_size, red);
            }
            lane_color cc = (i == ts->close_hover_tab)
                                ? lane_color_rgba(1, 1, 1, 1)
                                : lane_color_rgba(0.5, 0.5, 0.5, 1);
            double dd = ts->close_size * 0.45 * 0.5;
            lane_draw_line(d, ccx - dd, ccy - dd, ccx + dd, ccy + dd, cc, 1.4);
            lane_draw_line(d, ccx + dd, ccy - dd, ccx - dd, ccy + dd, cc, 1.4);
        }
    }

    double px = x + w - ts->plus_w - ts->pad_x;
    lane_color pfg = lane_color_rgba(0.6, 0.6, 0.6, 1);
    lane_draw_text(d, px, y + (h - 14) / 2, ts->font_desc, pfg, "+");
}
