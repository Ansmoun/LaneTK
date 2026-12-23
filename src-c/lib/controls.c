#include "lane/controls.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct lane_dropdown {
    lane_widget *base;
    char font_desc[64];
    char **options;
    int nopts, cap;
    int sel;
    int open;
    lane_ctrl_change_fn on_change;
    void *ud;
};

lane_dropdown *lane_dropdown_new(const char *font_desc)
{
    lane_dropdown *dd = calloc(1, sizeof *dd);
    if (!dd) return NULL;
    dd->base = lane_widget_new(NULL);
    if (!dd->base) { free(dd); return NULL; }
    snprintf(dd->font_desc, sizeof dd->font_desc, "%s",
             font_desc && *font_desc ? font_desc : "DejaVu Sans 11");
    dd->sel = -1;
    return dd;
}

static void dd_destroy(lane_widget *w) { (void)w; }

void lane_dropdown_free(lane_dropdown *dd)
{
    if (!dd) return;
    lane_dropdown_clear(dd);
    free(dd->options);
    dd->base->destroy = dd_destroy;
    lane_widget_free(dd->base);
    free(dd);
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"

void lane_dropdown_add(lane_dropdown *dd, const char *option)
{
    if (!dd || !option) return;
    if (dd->nopts == dd->cap) {
        int nc = dd->cap ? dd->cap * 2 : 8;
        char **no = realloc(dd->options, (size_t)nc * sizeof *no);
        if (!no) return;
        dd->options = no;
        dd->cap = nc;
    }
    dd->options[dd->nopts] = strdup(option);
    if (!dd->options[dd->nopts]) return;
    dd->nopts++;
}

void lane_dropdown_clear(lane_dropdown *dd)
{
    if (!dd) return;
    for (int i = 0; i < dd->nopts; i++) free(dd->options[i]);
    dd->nopts = 0;
    dd->sel = -1;
}

int lane_dropdown_count(const lane_dropdown *dd)
{
    return dd ? dd->nopts : 0;
}

int lane_dropdown_selected(const lane_dropdown *dd)
{
    return dd ? dd->sel : -1;
}

void lane_dropdown_select(lane_dropdown *dd, int index, int silent)
{
    if (!dd || index < 0 || index >= dd->nopts) return;
    if (dd->sel == index) return;
    dd->sel = index;
    if (!silent && dd->on_change)
        dd->on_change(dd, index, dd->ud);
}

void lane_dropdown_set_open(lane_dropdown *dd, int open)
{
    if (dd) dd->open = open ? 1 : 0;
}

int lane_dropdown_open(const lane_dropdown *dd)
{
    return dd ? dd->open : 0;
}

void lane_dropdown_set_change_cb(lane_dropdown *dd, lane_ctrl_change_fn cb,
                                 void *ud)
{
    if (!dd) return;
    dd->on_change = cb;
    dd->ud = ud;
}

int lane_dropdown_click_item(lane_dropdown *dd, int index)
{
    if (!dd || index < 0 || index >= dd->nopts) return 0;
    lane_dropdown_select(dd, index, 0);
    dd->open = 0;
    return 1;
}

int lane_dropdown_move(lane_dropdown *dd, int delta)
{
    if (!dd || dd->nopts == 0) return 0;
    int n = dd->sel + delta;
    if (n < 0) n = 0;
    if (n >= dd->nopts) n = dd->nopts - 1;
    lane_dropdown_select(dd, n, 0);
    return 1;
}

void lane_dropdown_draw(lane_dropdown *dd, lane_draw *d, double x, double y,
                        double w, double item_h)
{
    if (!dd || !d) return;
    const char *shown = dd->sel >= 0 && dd->sel < dd->nopts
                            ? dd->options[dd->sel] : "";
    lane_color bg = lane_color_rgba(0.13, 0.15, 0.19, 1);
    lane_color fg = lane_color_rgba(0.9, 0.9, 0.9, 1);
    lane_color sel = lane_color_rgba(0.42, 0.62, 0.86, 1);
    lane_draw_rect(d, x, y, w, item_h, bg);
    lane_draw_text(d, x + 8, y + (item_h - 12) / 2, dd->font_desc, fg, shown);
    lane_draw_text(d, x + w - 16, y + (item_h - 12) / 2, dd->font_desc, fg,
                   dd->open ? "▲" : "▼");
    if (dd->open) {
        for (int i = 0; i < dd->nopts; i++) {
            double iy = y + item_h * (i + 1);
            lane_draw_rect(d, x, iy, w, item_h,
                           i == dd->sel ? sel : bg);
            lane_draw_text(d, x + 8, iy + (item_h - 12) / 2, dd->font_desc,
                           i == dd->sel ? lane_color_rgba(0.05, 0.05, 0.07, 1)
                                        : fg,
                           dd->options[i]);
        }
    }
}

struct lane_check {
    lane_widget *base;
    char *label;
    int checked;
    lane_ctrl_change_fn on_change;
    void *ud;
};

lane_check *lane_check_new(const char *label, int checked)
{
    lane_check *ck = calloc(1, sizeof *ck);
    if (!ck) return NULL;
    ck->base = lane_widget_new(NULL);
    if (!ck->base) { free(ck); return NULL; }
    ck->label = label ? strdup(label) : NULL;
    ck->checked = checked ? 1 : 0;
    return ck;
}

static void ck_destroy(lane_widget *w)
{
    lane_check *ck = w ? w->ud : NULL;
    if (ck) free(ck->label);
}

void lane_check_free(lane_check *ck)
{
    if (!ck) return;
    ck->base->destroy = ck_destroy;
    ck->base->ud = ck;
    lane_widget_free(ck->base);
    free(ck);
}

int lane_check_checked(const lane_check *ck)
{
    return ck ? ck->checked : 0;
}

void lane_check_set(lane_check *ck, int v, int silent)
{
    if (!ck) return;
    v = v ? 1 : 0;
    if (ck->checked == v) return;
    ck->checked = v;
    if (!silent && ck->on_change)
        ck->on_change(ck, v, ck->ud);
}

void lane_check_toggle(lane_check *ck)
{
    if (ck) lane_check_set(ck, !ck->checked, 0);
}

void lane_check_set_change_cb(lane_check *ck, lane_ctrl_change_fn cb, void *ud)
{
    if (!ck) return;
    ck->on_change = cb;
    ck->ud = ud;
}

void lane_check_draw(lane_check *ck, lane_draw *d, double x, double y,
                     double box)
{
    if (!ck || !d) return;
    lane_color border = lane_color_rgba(0.45, 0.48, 0.55, 1);
    lane_color on = lane_color_rgba(0.42, 0.62, 0.86, 1);
    lane_draw_rect_outline(d, x, y, box, box, border, 1.2);
    if (ck->checked) {
        lane_draw_rect(d, x + box * 0.22, y + box * 0.22,
                       box * 0.56, box * 0.56, on);
    }
    if (ck->label) {
        lane_draw_text(d, x + box + 8, y + (box - 12) / 2, "DejaVu Sans 11",
                       lane_color_rgba(0.9, 0.9, 0.9, 1), ck->label);
    }
}

typedef struct {
    char *id;
    char *label;
} rg_item;

struct lane_radiogroup {
    lane_widget *base;
    char font_desc[64];
    rg_item *items;
    int n, cap;
    char *selected;
    double row_h;
    lane_radiogroup_theme theme;
    lane_ctrl_change_fn on_change;
    void *ud;
    lane_radiogroup_select_fn on_select;
    void *select_ud;
};

static int rg_find(const lane_radiogroup *rg, const char *id)
{
    if (!rg || !id) return -1;
    for (int i = 0; i < rg->n; i++)
        if (strcmp(rg->items[i].id, id) == 0) return i;
    return -1;
}

static void rg_recalc(lane_radiogroup *rg)
{
    double h = rg->n * rg->row_h;
    rg->base->min_w = 100;
    rg->base->max_w = 10000;
    rg->base->min_h = h;
    rg->base->max_h = h;
}

static int rg_replace(char **dst, const char *src)
{
    char *copy = strdup(src ? src : "");
    if (!copy) return -1;
    free(*dst);
    *dst = copy;
    return 0;
}

static void rg_draw_adapter(lane_widget *w, lane_draw *d);
static void rg_measure_adapter(const lane_widget *w, double minw, double minh,
                               double maxw, double maxh, double *out_minw,
                               double *out_minh, double *out_maxw,
                               double *out_maxh);
static void rg_press_adapter(lane_widget *w, double x, double y, int button,
                             void *ud);

lane_radiogroup *lane_radiogroup_new(const char *font_desc)
{
    lane_radiogroup *rg = calloc(1, sizeof *rg);
    if (!rg) return NULL;
    rg->base = lane_widget_new(NULL);
    if (!rg->base) {
        free(rg);
        return NULL;
    }
    rg->base->cud = rg;
    rg->base->draw = rg_draw_adapter;
    rg->base->measure = rg_measure_adapter;
    rg->base->on_mouse_press = rg_press_adapter;
    rg->base->event_ud = rg;
    snprintf(rg->font_desc, sizeof rg->font_desc, "%s",
             font_desc && *font_desc ? font_desc : "DejaVu Sans 11");
    rg->row_h = 30;
    rg->theme.bg_focus = lane_color_rgba(0.18, 0.22, 0.30, 1);
    rg->theme.separator = lane_color_rgba(0.45, 0.48, 0.55, 1);
    rg->theme.accent = lane_color_rgba(0.42, 0.62, 0.86, 1);
    rg->theme.fg = lane_color_rgba(0.9, 0.9, 0.9, 1);
    rg_recalc(rg);
    return rg;
}

void lane_radiogroup_free(lane_radiogroup *rg)
{
    if (!rg) return;
    for (int i = 0; i < rg->n; i++) {
        free(rg->items[i].id);
        free(rg->items[i].label);
    }
    free(rg->items);
    free(rg->selected);
    if (rg->base) {
        rg->base->destroy = NULL;
        rg->base->ud = NULL;
        lane_widget_free(rg->base);
    }
    free(rg);
}

void lane_radiogroup_add_item(lane_radiogroup *rg, const char *id,
                              const char *label)
{
    if (!rg || !id) return;
    if (rg->n == rg->cap) {
        int nc = rg->cap ? rg->cap * 2 : 4;
        rg_item *ni = realloc(rg->items, (size_t)nc * sizeof *ni);
        if (!ni) return;
        rg->items = ni;
        rg->cap = nc;
    }
    char *id_copy = strdup(id);
    char *label_copy = strdup(label ? label : "");
    if (!id_copy || !label_copy) {
        free(id_copy);
        free(label_copy);
        return;
    }
    rg->items[rg->n].id = id_copy;
    rg->items[rg->n].label = label_copy;
    rg->n++;
    rg_recalc(rg);
    lane_widget_damage(rg->base);
}

void lane_radiogroup_add(lane_radiogroup *rg, const char *label)
{
    if (label) lane_radiogroup_add_item(rg, label, label);
}

int lane_radiogroup_count(const lane_radiogroup *rg)
{
    return rg ? rg->n : 0;
}

int lane_radiogroup_selected(const lane_radiogroup *rg)
{
    return rg_find(rg, rg ? rg->selected : NULL);
}

const char *lane_radiogroup_selected_id(const lane_radiogroup *rg)
{
    return rg ? rg->selected : NULL;
}

static void rg_set_selected_id(lane_radiogroup *rg, const char *id,
                               int notify_old, int notify_new)
{
    if (!rg || !id) return;
    int changed = !rg->selected || strcmp(rg->selected, id) != 0;
    if (changed && rg_replace(&rg->selected, id) != 0) return;
    lane_widget_damage(rg->base);
    if (notify_old && changed && rg->on_change)
        rg->on_change(rg, rg_find(rg, id), rg->ud);
    if (notify_new && rg->on_select)
        rg->on_select(rg->selected, rg->select_ud);
}

void lane_radiogroup_set_selected(lane_radiogroup *rg, const char *id)
{
    rg_set_selected_id(rg, id, 0, 0);
}

void lane_radiogroup_select(lane_radiogroup *rg, int index, int silent)
{
    if (!rg || index < 0 || index >= rg->n) return;
    rg_set_selected_id(rg, rg->items[index].id, !silent, 0);
}

void lane_radiogroup_set_change_cb(lane_radiogroup *rg, lane_ctrl_change_fn cb,
                                   void *ud)
{
    if (!rg) return;
    rg->on_change = cb;
    rg->ud = ud;
}

void lane_radiogroup_set_select_cb(lane_radiogroup *rg,
                                   lane_radiogroup_select_fn cb, void *ud)
{
    if (!rg) return;
    rg->on_select = cb;
    rg->select_ud = ud;
}

void lane_radiogroup_set_row_h(lane_radiogroup *rg, double row_h)
{
    if (!rg) return;
    rg->row_h = row_h > 0 ? row_h : 30;
    rg_recalc(rg);
    if (rg->base->window) lane_widget_invalidate_layout(rg->base);
}

void lane_radiogroup_set_theme(lane_radiogroup *rg,
                               const lane_radiogroup_theme *theme)
{
    if (rg && theme) {
        rg->theme = *theme;
        lane_widget_damage(rg->base);
    }
}

int lane_radiogroup_press(lane_radiogroup *rg, double x, double y, int button)
{
    (void)x;
    if (!rg || button != 1 || rg->row_h <= 0) return 0;
    int index = (int)floor(y / rg->row_h);
    if (index < 0 || index >= rg->n) return 0;
    rg_set_selected_id(rg, rg->items[index].id, 1, 1);
    return 1;
}

lane_widget *lane_radiogroup_widget(lane_radiogroup *rg)
{
    return rg ? rg->base : NULL;
}

static void rg_draw_internal(lane_radiogroup *rg, lane_draw *d, double x,
                             double y, double w, double row_h)
{
    if (!rg || !d || row_h <= 0) return;
    for (int i = 0; i < rg->n; i++) {
        double ry = y + row_h * i;
        int selected = rg->selected &&
                       strcmp(rg->items[i].id, rg->selected) == 0;
        if (selected)
            lane_draw_rounded_rect(d, x, ry + 2, w, row_h - 4, 6,
                                   rg->theme.bg_focus);
        double cx = x + 16;
        double cy = ry + row_h / 2;
        cairo_new_path(d->cr);
        cairo_set_line_width(d->cr, 1.5);
        cairo_set_source_rgba(d->cr, rg->theme.separator.r,
                              rg->theme.separator.g, rg->theme.separator.b,
                              rg->theme.separator.a);
        cairo_arc(d->cr, cx, cy, 7, 0, 2 * M_PI);
        cairo_stroke(d->cr);
        if (selected) {
            cairo_new_path(d->cr);
            cairo_set_source_rgba(d->cr, rg->theme.accent.r,
                                  rg->theme.accent.g, rg->theme.accent.b,
                                  rg->theme.accent.a);
            cairo_arc(d->cr, cx, cy, 4, 0, 2 * M_PI);
            cairo_fill(d->cr);
        }
        lane_draw_text(d, cx + 14, ry + (row_h - 15) / 2,
                       rg->font_desc, rg->theme.fg, rg->items[i].label);
    }
}

void lane_radiogroup_draw_in(lane_radiogroup *rg, lane_draw *d, double x,
                             double y, double w)
{
    if (!rg) return;
    if (w <= 0) w = rg->base->w > 0 ? rg->base->w : 100;
    rg_draw_internal(rg, d, x, y, w, rg->row_h);
}

void lane_radiogroup_draw(lane_radiogroup *rg, lane_draw *d, double x,
                          double y, double row_h)
{
    if (!rg) return;
    double w = rg->base->w > 0 ? rg->base->w : 100;
    rg_draw_internal(rg, d, x, y, w, row_h);
}

static void rg_draw_adapter(lane_widget *w, lane_draw *d)
{
    lane_radiogroup *rg = w->cud;
    if (rg) lane_radiogroup_draw_in(rg, d, w->x, w->y, w->w);
}

static void rg_measure_adapter(const lane_widget *w, double minw, double minh,
                               double maxw, double maxh, double *out_minw,
                               double *out_minh, double *out_maxw,
                               double *out_maxh)
{
    const lane_radiogroup *rg = w->cud;
    if (!rg || !rg->base) return;
    if (out_minw) *out_minw = minw + rg->base->min_w;
    if (out_minh) *out_minh = minh + rg->base->min_h;
    if (out_maxw) *out_maxw = maxw + rg->base->max_w;
    if (out_maxh) *out_maxh = maxh + rg->base->max_h;
}

static void rg_press_adapter(lane_widget *w, double x, double y, int button,
                             void *ud)
{
    (void)ud;
    lane_radiogroup *rg = w->cud;
    if (rg) lane_radiogroup_press(rg, x, y, button);
}
