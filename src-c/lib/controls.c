#include "lane/controls.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

struct lane_radiogroup {
    lane_widget *base;
    char font_desc[64];
    char **labels;
    int n, cap;
    int sel;
    lane_ctrl_change_fn on_change;
    void *ud;
};

lane_radiogroup *lane_radiogroup_new(const char *font_desc)
{
    lane_radiogroup *rg = calloc(1, sizeof *rg);
    if (!rg) return NULL;
    rg->base = lane_widget_new(NULL);
    if (!rg->base) { free(rg); return NULL; }
    snprintf(rg->font_desc, sizeof rg->font_desc, "%s",
             font_desc && *font_desc ? font_desc : "DejaVu Sans 11");
    rg->sel = -1;
    return rg;
}

static void rg_destroy(lane_widget *w) { (void)w; }

void lane_radiogroup_free(lane_radiogroup *rg)
{
    if (!rg) return;
    for (int i = 0; i < rg->n; i++) free(rg->labels[i]);
    free(rg->labels);
    rg->base->destroy = rg_destroy;
    lane_widget_free(rg->base);
    free(rg);
}

void lane_radiogroup_add(lane_radiogroup *rg, const char *label)
{
    if (!rg || !label) return;
    if (rg->n == rg->cap) {
        int nc = rg->cap ? rg->cap * 2 : 4;
        char **nl = realloc(rg->labels, (size_t)nc * sizeof *nl);
        if (!nl) return;
        rg->labels = nl;
        rg->cap = nc;
    }
    rg->labels[rg->n] = strdup(label);
    if (!rg->labels[rg->n]) return;
    rg->n++;
}

int lane_radiogroup_count(const lane_radiogroup *rg)
{
    return rg ? rg->n : 0;
}

int lane_radiogroup_selected(const lane_radiogroup *rg)
{
    return rg ? rg->sel : -1;
}

void lane_radiogroup_select(lane_radiogroup *rg, int index, int silent)
{
    if (!rg || index < 0 || index >= rg->n) return;
    if (rg->sel == index) return;
    rg->sel = index;
    if (!silent && rg->on_change)
        rg->on_change(rg, index, rg->ud);
}

void lane_radiogroup_set_change_cb(lane_radiogroup *rg, lane_ctrl_change_fn cb,
                                   void *ud)
{
    if (!rg) return;
    rg->on_change = cb;
    rg->ud = ud;
}

void lane_radiogroup_draw(lane_radiogroup *rg, lane_draw *d, double x,
                          double y, double row_h)
{
    if (!rg || !d) return;
    lane_color ring = lane_color_rgba(0.45, 0.48, 0.55, 1);
    lane_color dot = lane_color_rgba(0.42, 0.62, 0.86, 1);
    lane_color fg = lane_color_rgba(0.9, 0.9, 0.9, 1);
    for (int i = 0; i < rg->n; i++) {
        double cy = y + row_h * i + row_h / 2;
        lane_draw_rect_outline(d, x, cy - 6, 12, 12, ring, 1.2);
        if (i == rg->sel)
            lane_draw_rect(d, x + 3, cy - 3, 6, 6, dot);
        lane_draw_text(d, x + 20, cy - 6, rg->font_desc, fg, rg->labels[i]);
    }
}
