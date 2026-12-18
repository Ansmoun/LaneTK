#include "lane/kv.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

lane_kv *lane_kv_new(double key_width, double row_height)
{
    lane_kv *kv = calloc(1, sizeof *kv);
    if (!kv) return NULL;
    kv->base = lane_widget_new(NULL);
    kv->base->anim_kind = LANE_ANIM_KIND_KV;
    kv->base->anim_target = kv;
    if (!kv->base) { free(kv); return NULL; }
    kv->base->cud = kv;
    kv->key_width = key_width > 0 ? key_width : 90;
    kv->row_height = row_height > 0 ? row_height : 16;
    kv->row_spacing = 4;
    kv->col_gap = 8;
    kv->alpha = 1.0;
    kv->key_color = lane_color_rgba(0.55, 0.55, 0.60, 1.0);
    kv->value_color = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    snprintf(kv->key_font, sizeof kv->key_font, "DejaVu Sans 10");
    snprintf(kv->value_font, sizeof kv->value_font, "DejaVu Sans Mono 11");
    kv->value_align = LANE_ALIGN_RIGHT;
    return kv;
}

void lane_kv_free(lane_kv *kv)
{
    if (!kv) return;
    for (int i = 0; i < kv->nrows; i++) {
        free(kv->ids[i]);
        free(kv->labels[i]);
        free(kv->formats[i]);
        free(kv->values[i]);
        free(kv->markups[i]);
    }
    free(kv->ids);
    free(kv->labels);
    free(kv->formats);
    free(kv->values);
    free(kv->markups);
    free(kv->key_w);
    if (kv->base) {
        kv->base->destroy = NULL;
        lane_widget_free(kv->base);
    }
    free(kv);
}

static int kv_find(const lane_kv *kv, const char *id)
{
    for (int i = 0; i < kv->nrows; i++)
        if (strcmp(kv->ids[i], id) == 0) return i;
    return -1;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
int lane_kv_add_row(lane_kv *kv, const char *id, const char *label,
                    const char *format)
{
    if (!kv || !id || kv_find(kv, id) >= 0) return -1;
    if (kv->nrows == kv->cap) {
        int ncap = kv->cap ? kv->cap * 2 : 8;
        char **ni = realloc(kv->ids, (size_t)ncap * sizeof *ni);
        if (!ni) return -1;
        kv->ids = ni;
        char **nl = realloc(kv->labels, (size_t)ncap * sizeof *nl);
        if (!nl) return -1;
        kv->labels = nl;
        char **nf = realloc(kv->formats, (size_t)ncap * sizeof *nf);
        if (!nf) return -1;
        kv->formats = nf;
        char **nv = realloc(kv->values, (size_t)ncap * sizeof *nv);
        if (!nv) return -1;
        kv->values = nv;
        char **nm = realloc(kv->markups, (size_t)ncap * sizeof *nm);
        if (!nm) return -1;
        kv->markups = nm;
        double *nk = realloc(kv->key_w, (size_t)ncap * sizeof *nk);
        if (!nk) return -1;
        kv->key_w = nk;
        kv->cap = ncap;
    }
    int i = kv->nrows;
    kv->ids[i] = strdup(id);
    kv->labels[i] = strdup(label ? label : "");
    kv->formats[i] = format ? strdup(format) : NULL;
    kv->values[i] = strdup("--");
    kv->markups[i] = NULL;
    kv->key_w[i] = 0;
    kv->nrows++;
    kv->min_w = kv->key_width + kv->col_gap + 60;
    kv->min_h = kv->nrows * kv->row_height
        + (kv->nrows - 1) * kv->row_spacing;
    return 0;
}
#pragma GCC diagnostic pop

int lane_kv_set(lane_kv *kv, const char *id, double value)
{
    if (!kv) return -1;
    int i = kv_find(kv, id);
    if (i < 0) return -1;
    char buf[128];
    if (kv->formats[i])
        snprintf(buf, sizeof buf, kv->formats[i], value);
    else
        snprintf(buf, sizeof buf, "%g", value);
    free(kv->values[i]);
    free(kv->markups[i]);
    kv->markups[i] = NULL;
    kv->values[i] = strdup(buf);
    return 0;
}

int lane_kv_set_text(lane_kv *kv, const char *id, const char *text)
{
    if (!kv) return -1;
    int i = kv_find(kv, id);
    if (i < 0) return -1;
    free(kv->values[i]);
    free(kv->markups[i]);
    kv->markups[i] = NULL;
    kv->values[i] = strdup(text ? text : "");
    return 0;
}

int lane_kv_set_markup(lane_kv *kv, const char *id, const char *markup)
{
    if (!kv) return -1;
    int i = kv_find(kv, id);
    if (i < 0) return -1;
    free(kv->markups[i]);
    kv->markups[i] = strdup(markup ? markup : "");
    return 0;
}

int lane_kv_count(const lane_kv *kv)
{
    return kv ? kv->nrows : 0;
}

static void kv_measure_keys(lane_kv *kv, lane_draw *d)
{
    double max_key_w = 0;
    for (int i = 0; i < kv->nrows; i++) {
        double kw = 0;
        lane_draw_text_width(d, kv->key_font, kv->labels[i], &kw);
        kv->key_w[i] = kw;
        if (kw > max_key_w) max_key_w = kw;
    }
    kv->min_w = max_key_w + kv->col_gap + 60;
    kv->min_h = kv->nrows > 0
        ? kv->nrows * kv->row_height + (kv->nrows - 1) * kv->row_spacing
        : 0;
}

void lane_kv_set_alpha(lane_kv *kv, double alpha)
{
    if (!kv) return;
    kv->alpha = alpha < 0 ? 0 : (alpha > 1 ? 1 : alpha);
}

void lane_kv_draw(lane_kv *kv, lane_draw *d,
                  double x, double y, double w, double h)
{
    if (!kv || !d || kv->nrows == 0) return;
    kv_measure_keys(kv, d);

    int n = kv->nrows;
    double total = n * kv->row_height + (n - 1) * kv->row_spacing;
    double row_h = kv->row_height;
    double row_gap = kv->row_spacing;
    if (total > 0 && h > total) {
        row_h = row_h + floor((h - total) / n);
    } else if (total > 0 && h < total && h > 0) {
        double scale = h / total;
        row_h = row_h * scale > 12 ? floor(row_h * scale) : 12;
        row_gap = row_gap * scale > 1 ? floor(row_gap * scale) : 1;
    }

    double max_key_w = 0;
    for (int i = 0; i < n; i++)
        if (kv->key_w[i] > max_key_w) max_key_w = kv->key_w[i];
    double key_w = kv->key_width > max_key_w ? kv->key_width : max_key_w;
    if (key_w + kv->col_gap + 40 > w)
        key_w = w - kv->col_gap - 40 > 40 ? w - kv->col_gap - 40 : 40;

    double key_lh = 12, value_lh = 14;
    {
        double kw = 0, kh = 0;
        lane_draw_text_extent(d, kv->key_font, "Ag", &kw, &kh);
        if (kh > 0) key_lh = kh;
        lane_draw_text_extent(d, kv->value_font, "Ag", &kw, &kh);
        if (kh > 0) value_lh = kh;
    }

    double cy = y;
    for (int i = 0; i < n; i++) {
        double val_w = w - key_w - kv->col_gap;
        lane_draw_text(d, x, cy + (row_h - key_lh) / 2.0,
                       kv->key_font, lane_color_rgba(kv->key_color.r, kv->key_color.g, kv->key_color.b, kv->key_color.a * kv->alpha),
                       kv->labels[i]);
        lane_draw_text_ex(d, x + key_w + kv->col_gap,
                          cy + (row_h - value_lh) / 2.0,
                          kv->value_font, lane_color_rgba(kv->value_color.r, kv->value_color.g,
                                   kv->value_color.b,
                                   kv->value_color.a * kv->alpha),
                          kv->markups[i] ? kv->markups[i] : kv->values[i],
                          kv->markups[i] != NULL,
                          kv->markups[i] ? val_w : 0);
        cy = cy + row_h + row_gap;
    }
}
