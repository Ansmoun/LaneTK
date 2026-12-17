#include "lane/pillrow.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

lane_pillrow *lane_pillrow_new(double gap, double pad_x, double pad_y)
{
    lane_pillrow *pr = calloc(1, sizeof *pr);
    if (!pr) return NULL;
    pr->base = lane_widget_new(NULL);
    if (!pr->base) { free(pr); return NULL; }
    pr->base->cud = pr;
    pr->gap = gap > 0 ? gap : 6;
    pr->pad_x = pad_x > 0 ? pad_x : 8;
    pr->pad_y = pad_y > 0 ? pad_y : 3;
    pr->radius = 3;
    snprintf(pr->label_font, sizeof pr->label_font, "DejaVu Sans 8");
    snprintf(pr->value_font, sizeof pr->value_font, "DejaVu Sans Bold 10");
    pr->bg_color = lane_color_rgba(0x3c / 255.0, 0x38 / 255.0, 0x36 / 255.0, 1.0);
    pr->label_color = lane_color_rgba(0.55, 0.55, 0.60, 1.0);
    pr->default_value_color = lane_color_rgba(0.9, 0.9, 0.9, 1.0);
    return pr;
}

void lane_pillrow_free(lane_pillrow *pr)
{
    if (!pr) return;
    for (int i = 0; i < pr->nitems; i++) {
        free(pr->items[i].id);
        free(pr->items[i].label);
        free(pr->items[i].value);
    }
    free(pr->items);
    if (pr->base) {
        pr->base->destroy = NULL;
        lane_widget_free(pr->base);
    }
    free(pr);
}

static lane_pillrow_item *pillrow_find(lane_pillrow *pr, const char *id)
{
    for (int i = 0; i < pr->nitems; i++)
        if (strcmp(pr->items[i].id, id) == 0) return &pr->items[i];
    return NULL;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
int lane_pillrow_add(lane_pillrow *pr, const char *id, const char *label,
                     const char *value, const lane_color *color)
{
    if (!pr || !id || pillrow_find(pr, id)) return -1;
    if (pr->nitems == pr->cap) {
        int ncap = pr->cap ? pr->cap * 2 : 8;
        lane_pillrow_item *ni = realloc(pr->items,
                                        (size_t)ncap * sizeof *ni);
        if (!ni) return -1;
        pr->items = ni;
        pr->cap = ncap;
    }
    lane_pillrow_item *it = &pr->items[pr->nitems];
    memset(it, 0, sizeof *it);
    it->id = strdup(id);
    it->label = strdup(label && label[0] ? label : id);
    it->value = strdup(value && value[0] ? value : "--");
    if (!it->id || !it->label || !it->value) {
        free(it->id);
        free(it->label);
        free(it->value);
        return -1;
    }
    if (color) {
        it->color = *color;
        it->has_color = 1;
    } else {
        it->color = pr->default_value_color;
    }
    pr->nitems++;
    return 0;
}
#pragma GCC diagnostic pop

static void pillrow_item_measure(lane_pillrow *pr, lane_pillrow_item *it,
                                 lane_draw *d)
{
    double lw = 0, vw = 0, lh = 0, vh = 0;
    lane_draw_text_extent(d, pr->label_font, it->label, &lw, &lh);
    lane_draw_text_extent(d, pr->value_font, it->value, &vw, &vh);
    it->label_w = lw;
    it->value_w = vw;
    double reserve_w = 0;
    lane_draw_text_width(d, pr->value_font, "100%", &reserve_w);
    double value_col = vw > reserve_w ? vw : reserve_w;
    it->h = (lh > vh ? lh : vh) + pr->pad_y * 2;
    it->w = pr->pad_x * 2 + lw + 6 + value_col;
}

int lane_pillrow_set(lane_pillrow *pr, const char *id, const char *value,
                     const lane_color *color, lane_draw *d)
{
    if (!pr) return -1;
    lane_pillrow_item *it = pillrow_find(pr, id);
    if (!it) return -1;
    int changed = 0;
    if (value) {
        char *nv = strdup(value);
        if (!nv) return -1;
        free(it->value);
        it->value = nv;
        changed = 1;
    }
    if (color) {
        it->color = *color;
        it->has_color = 1;
        changed = 1;
    }
    if (changed && d) pillrow_item_measure(pr, it, d);
    return 0;
}

int lane_pillrow_set_color(lane_pillrow *pr, const char *id,
                           const lane_color *color)
{
    if (!pr) return -1;
    lane_pillrow_item *it = pillrow_find(pr, id);
    if (!it) return -1;
    if (color) {
        it->color = *color;
        it->has_color = 1;
    } else {
        it->color = pr->default_value_color;
        it->has_color = 0;
    }
    return 0;
}

int lane_pillrow_count(const lane_pillrow *pr)
{
    return pr ? pr->nitems : 0;
}

void lane_pillrow_measure(lane_pillrow *pr, lane_draw *d)
{
    if (!pr || !d) return;
    double max_h = 0, total_w = 0;
    for (int i = 0; i < pr->nitems; i++) {
        lane_pillrow_item *it = &pr->items[i];
        pillrow_item_measure(pr, it, d);
        if (it->h > max_h) max_h = it->h;
        total_w += it->w;
        if (i < pr->nitems - 1) total_w += pr->gap;
    }
    pr->min_h = max_h;
    pr->min_w = total_w;
}

void lane_pillrow_layout(lane_pillrow *pr, double x, double y,
                         double w, double h)
{
    if (!pr) return;
    pr->x0 = x;
    pr->y0 = y;
    pr->x1 = x + w;
    pr->y1 = y + h;
    pr->base->x = x;
    pr->base->y = y;
    pr->base->w = w;
    pr->base->h = h;
    double cy = y + floor((h - pr->min_h) / 2);
    double cx = x;
    for (int i = 0; i < pr->nitems; i++) {
        lane_pillrow_item *it = &pr->items[i];
        it->x = cx;
        it->y = cy;
        cx += it->w + pr->gap;
    }
}

void lane_pillrow_draw(lane_pillrow *pr, lane_draw *d)
{
    if (!pr || !d) return;
    lane_pillrow_measure(pr, d);
    for (int i = 0; i < pr->nitems; i++) {
        lane_pillrow_item *it = &pr->items[i];
        lane_draw_rounded_rect(d, it->x, it->y, it->w, it->h,
                               pr->radius, pr->bg_color);

        double lh = 0, vh = 0, lw = 0, vw = 0;
        lane_draw_text_extent(d, pr->label_font, it->label, &lw, &lh);
        lane_draw_text_extent(d, pr->value_font, it->value, &vw, &vh);
        it->label_w = lw;
        it->value_w = vw;

        lane_draw_text(d, it->x + pr->pad_x, it->y + (it->h - lh) / 2,
                       pr->label_font, pr->label_color, it->label);
        lane_draw_text(d, it->x + it->w - pr->pad_x - vw,
                       it->y + (it->h - vh) / 2,
                       pr->value_font, it->color, it->value);
    }
}
