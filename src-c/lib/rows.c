#include "lane/rows.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

lane_rows *lane_rows_new(double group_width, double name_width,
                         double value_width, double row_height)
{
    lane_rows *r = calloc(1, sizeof *r);
    if (!r) return NULL;
    r->base = lane_widget_new(NULL);
    if (!r->base) { free(r); return NULL; }
    r->base->cud = r;
    r->group_width = group_width > 0 ? group_width : 48;
    r->name_width = name_width > 0 ? name_width : 110;
    r->value_width = value_width > 0 ? value_width : 60;
    r->row_height = row_height > 0 ? row_height : 16;
    r->row_spacing = 4;
    r->col_gap = 6;
    snprintf(r->group_font, sizeof r->group_font, "DejaVu Sans 10");
    snprintf(r->name_font, sizeof r->name_font, "DejaVu Sans 10");
    snprintf(r->value_font, sizeof r->value_font, "DejaVu Sans Mono 10");
    r->group_color = lane_color_rgba(0.55, 0.55, 0.60, 1.0);
    r->name_color = lane_color_rgba(0.85, 0.85, 0.90, 1.0);
    r->value_color = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    r->value_align_right = 1;
    return r;
}

void lane_rows_free(lane_rows *r)
{
    if (!r) return;
    for (int i = 0; i < r->nrows; i++) {
        free(r->ids[i]);
        free(r->groups[i]);
        free(r->names[i]);
        free(r->values[i]);
        free(r->markups[i]);
    }
    free(r->ids);
    free(r->groups);
    free(r->names);
    free(r->values);
    free(r->markups);
    if (r->base) {
        r->base->destroy = NULL;
        lane_widget_free(r->base);
    }
    free(r);
}

static int rows_find(const lane_rows *r, const char *id)
{
    for (int i = 0; i < r->nrows; i++)
        if (strcmp(r->ids[i], id) == 0) return i;
    return -1;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
int lane_rows_add_row(lane_rows *r, const char *id, const char *group,
                      const char *name)
{
    if (!r || !id || rows_find(r, id) >= 0) return -1;
    if (r->nrows == r->cap) {
        int ncap = r->cap ? r->cap * 2 : 8;
        char **ni = realloc(r->ids, (size_t)ncap * sizeof *ni);
        if (!ni) return -1;
        r->ids = ni;
        char **ng = realloc(r->groups, (size_t)ncap * sizeof *ng);
        if (!ng) return -1;
        r->groups = ng;
        char **nn = realloc(r->names, (size_t)ncap * sizeof *nn);
        if (!nn) return -1;
        r->names = nn;
        char **nv = realloc(r->values, (size_t)ncap * sizeof *nv);
        if (!nv) return -1;
        r->values = nv;
        char **nm = realloc(r->markups, (size_t)ncap * sizeof *nm);
        if (!nm) return -1;
        r->markups = nm;
        r->cap = ncap;
    }
    int i = r->nrows;
    r->ids[i] = strdup(id);
    r->groups[i] = strdup(group ? group : "");
    r->names[i] = strdup(name ? name : "");
    r->values[i] = strdup("--");
    r->markups[i] = NULL;
    r->nrows++;
    return 0;
}
#pragma GCC diagnostic pop

int lane_rows_set(lane_rows *r, const char *id, double value,
                  const char *format)
{
    if (!r) return -1;
    int i = rows_find(r, id);
    if (i < 0) return -1;
    char buf[128];
    if (format)
        snprintf(buf, sizeof buf, format, value);
    else
        snprintf(buf, sizeof buf, "%g", value);
    free(r->values[i]);
    free(r->markups[i]);
    r->markups[i] = NULL;
    r->values[i] = strdup(buf);
    return 0;
}

int lane_rows_set_text(lane_rows *r, const char *id, const char *text)
{
    if (!r) return -1;
    int i = rows_find(r, id);
    if (i < 0) return -1;
    free(r->values[i]);
    free(r->markups[i]);
    r->markups[i] = NULL;
    r->values[i] = strdup(text ? text : "");
    return 0;
}

int lane_rows_set_markup(lane_rows *r, const char *id, const char *markup)
{
    if (!r) return -1;
    int i = rows_find(r, id);
    if (i < 0) return -1;
    free(r->markups[i]);
    r->markups[i] = strdup(markup ? markup : "");
    return 0;
}

int lane_rows_count(const lane_rows *r)
{
    return r ? r->nrows : 0;
}

void lane_rows_draw(lane_rows *r, lane_draw *d,
                    double x, double y, double w, double h)
{
    if (!r || !d || r->nrows == 0) return;
    int n = r->nrows;

    double total = n * r->row_height + (n - 1) * r->row_spacing;
    double row_h = r->row_height;
    double row_gap = r->row_spacing;
    if (total > 0 && h > total) {
        row_h = row_h + floor((h - total) / n);
    } else if (total > 0 && h < total && h > 0) {
        double scale = h / total;
        row_h = floor(row_h * scale) > 12 ? floor(row_h * scale) : 12;
        row_gap = floor(row_gap * scale) > 1 ? floor(row_gap * scale) : 1;
    }

    double max_group_w = 0, max_name_w = 0, max_value_w = 0;
    for (int i = 0; i < n; i++) {
        double gw = 0, nw = 0, vw = 0;
        lane_draw_text_width(d, r->group_font, r->groups[i], &gw);
        lane_draw_text_width(d, r->name_font, r->names[i], &nw);
        lane_draw_text_width(d, r->value_font,
                             r->markups[i] ? r->markups[i] : r->values[i],
                             &vw);
        if (gw > max_group_w) max_group_w = gw;
        if (nw > max_name_w) max_name_w = nw;
        if (vw > max_value_w) max_value_w = vw;
    }
    max_group_w = max_group_w > r->group_width ? max_group_w : r->group_width;
    max_name_w = max_name_w > r->name_width ? max_name_w : r->name_width;
    max_value_w = max_value_w > r->value_width ? max_value_w : r->value_width;

    double needed = max_group_w + max_name_w + max_value_w + r->col_gap * 2;
    double group_w, name_w, value_w;
    if (needed <= w) {
        group_w = max_group_w;
        double extra = w - needed;
        double half = floor(extra / 2);
        name_w = max_name_w + half;
        value_w = max_value_w + (extra - half);
    } else {
        double scale = needed > 0 ? w / needed : 0;
        group_w = floor(max_group_w * scale);
        name_w = floor(max_name_w * scale);
        value_w = floor(max_value_w * scale);
    }

    double key_lh = 12, name_lh = 12, value_lh = 12;
    {
        double kw = 0, kh = 0;
        lane_draw_text_extent(d, r->group_font, "Ag", &kw, &kh);
        if (kh > 0) key_lh = kh;
        lane_draw_text_extent(d, r->name_font, "Ag", &kw, &kh);
        if (kh > 0) name_lh = kh;
        lane_draw_text_extent(d, r->value_font, "Ag", &kw, &kh);
        if (kh > 0) value_lh = kh;
    }

    double cy = y;
    for (int i = 0; i < n; i++) {
        double nx0 = x + group_w + r->col_gap;
        double nx1 = nx0 + name_w;
        double vx0 = x + w - value_w;
        if (vx0 < nx1 + r->col_gap) vx0 = nx1 + r->col_gap;

        lane_draw_text(d, x, cy + (row_h - key_lh) / 2.0,
                       r->group_font, r->group_color, r->groups[i]);
        lane_draw_text(d, nx0, cy + (row_h - name_lh) / 2.0,
                       r->name_font, r->name_color, r->names[i]);
        lane_draw_text_ex(d, vx0, cy + (row_h - value_lh) / 2.0,
                          r->value_font, r->value_color,
                          r->markups[i] ? r->markups[i] : r->values[i],
                          r->markups[i] != NULL, 0);
        cy = cy + row_h + row_gap;
    }
}
