#include "lane/pills.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

lane_pills *lane_pills_new(double gap, double pad_x, double pad_y)
{
    lane_pills *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->base = lane_widget_new(NULL);
    if (!p->base) { free(p); return NULL; }
    p->base->cud = p;
    p->gap = gap > 0 ? gap : 6;
    p->pad_x = pad_x > 0 ? pad_x : 8;
    p->pad_y = pad_y > 0 ? pad_y : 3;
    p->radius = 0;
    snprintf(p->font, sizeof p->font, "DejaVu Sans 10");
    p->text_color = lane_color_rgba(0.10, 0.10, 0.14, 1.0);
    return p;
}

void lane_pills_free(lane_pills *p)
{
    if (!p) return;
    for (int i = 0; i < p->nitems; i++) {
        free(p->items[i].id);
        free(p->items[i].text);
    }
    free(p->items);
    if (p->base) {
        p->base->destroy = NULL;
        lane_widget_free(p->base);
    }
    free(p);
}

static lane_pill *pills_find(lane_pills *p, const char *id)
{
    for (int i = 0; i < p->nitems; i++)
        if (strcmp(p->items[i].id, id) == 0) return &p->items[i];
    return NULL;
}

int lane_pills_add(lane_pills *p, const char *id, const char *text,
                   const lane_color *color)
{
    if (!p || !id || !text || pills_find(p, id)) return -1;
    if (p->nitems == p->cap) {
        int ncap = p->cap ? p->cap * 2 : 8;
        lane_pill *ni = realloc(p->items, (size_t)ncap * sizeof *ni);
        if (!ni) return -1;
        p->items = ni;
        p->cap = ncap;
    }
    lane_pill *it = &p->items[p->nitems];
    memset(it, 0, sizeof *it);
    it->id = strdup(id);
    it->text = strdup(text);
    if (!it->id || !it->text) {
        free(it->id);
        free(it->text);
        return -1;
    }
    if (color) {
        it->color = *color;
        it->has_color = 1;
    } else {
        it->color = lane_color_rgba(0x8e / 255.0, 0xc0 / 255.0, 0x7c / 255.0, 1.0);
    }
    p->nitems++;
    return 0;
}

int lane_pills_set(lane_pills *p, const char *id, const char *text,
                   lane_draw *d)
{
    if (!p) return -1;
    lane_pill *it = pills_find(p, id);
    if (!it) return -1;
    char *nt = strdup(text ? text : "");
    if (!nt) return -1;
    free(it->text);
    it->text = nt;
    if (d) {
        lane_draw_text_extent(d, p->font, it->text, &it->text_w, &it->text_h);
        it->w = it->text_w + p->pad_x * 2;
        it->h = it->text_h + p->pad_y * 2;
    }
    return 0;
}

int lane_pills_set_color(lane_pills *p, const char *id,
                         const lane_color *color)
{
    if (!p) return -1;
    lane_pill *it = pills_find(p, id);
    if (!it) return -1;
    if (color) {
        it->color = *color;
        it->has_color = 1;
    } else {
        it->has_color = 0;
    }
    return 0;
}

int lane_pills_count(const lane_pills *p)
{
    return p ? p->nitems : 0;
}

void lane_pills_measure(lane_pills *p, lane_draw *d)
{
    if (!p || !d) return;
    double total_w = 0, max_h = 0;
    for (int i = 0; i < p->nitems; i++) {
        lane_pill *it = &p->items[i];
        lane_draw_text_extent(d, p->font, it->text, &it->text_w, &it->text_h);
        it->w = it->text_w + p->pad_x * 2;
        it->h = it->text_h + p->pad_y * 2;
        total_w += it->w;
        if (i < p->nitems - 1) total_w += p->gap;
        if (it->h > max_h) max_h = it->h;
    }
    p->min_w = total_w;
    p->min_h = max_h;
}

void lane_pills_layout(lane_pills *p, double x, double y, double w, double h)
{
    if (!p) return;
    p->base->x = x;
    p->base->y = y;
    p->base->w = w;
    p->base->h = h;
    double cx = x;
    double cy = y + (h - p->min_h) / 2;
    for (int i = 0; i < p->nitems; i++) {
        lane_pill *it = &p->items[i];
        it->x = cx;
        it->y = cy;
        cx += it->w + p->gap;
    }
}

void lane_pills_draw(lane_pills *p, lane_draw *d)
{
    if (!p || !d) return;
    lane_pills_measure(p, d);
    for (int i = 0; i < p->nitems; i++) {
        lane_pill *it = &p->items[i];
        double radius = p->has_radius ? p->radius : it->h / 2;
        lane_draw_rounded_rect(d, it->x, it->y, it->w, it->h, radius,
                               it->color);
        lane_draw_text(d, it->x + p->pad_x,
                       it->y + (it->h - it->text_h) / 2,
                       p->font, p->text_color, it->text);
    }
}
