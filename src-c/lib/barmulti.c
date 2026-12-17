#include "lane/barmulti.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lane/dataviz.h"

lane_barmulti *lane_barmulti_new(int legend_cols, double bar_height)
{
    lane_barmulti *bm = calloc(1, sizeof *bm);
    if (!bm) return NULL;
    bm->base = lane_widget_new(NULL);
    if (!bm->base) { free(bm); return NULL; }
    bm->base->cud = bm;
    bm->bar_height = bar_height > 0 ? bar_height : 18;
    bm->bar_radius = bm->bar_height / 2;
    bm->bar_bg = lane_color_rgba(0x3c / 255.0, 0x38 / 255.0, 0x36 / 255.0, 1.0);
    bm->legend_cols = legend_cols > 0 ? legend_cols : 2;
    bm->legend_cols_min = 1;
    bm->legend_gap_y = 4;
    bm->legend_gap_x = 12;
    bm->legend_dot = 10;
    snprintf(bm->legend_font, sizeof bm->legend_font, "DejaVu Sans 10");
    bm->legend_color = lane_color_rgba(0.75, 0.75, 0.80, 1.0);
    snprintf(bm->value_format, sizeof bm->value_format, "%s", "%.1f");
    return bm;
}

void lane_barmulti_free(lane_barmulti *bm)
{
    if (!bm) return;
    for (int i = 0; i < bm->nsegs; i++) {
        free(bm->segs[i].id);
        free(bm->segs[i].label);
        free(bm->segs[i].value_str);
    }
    free(bm->segs);
    if (bm->base) {
        bm->base->destroy = NULL;
        lane_widget_free(bm->base);
    }
    free(bm);
}

static lane_barmulti_seg *barmulti_find(lane_barmulti *bm, const char *id)
{
    for (int i = 0; i < bm->nsegs; i++)
        if (strcmp(bm->segs[i].id, id) == 0) return &bm->segs[i];
    return NULL;
}

int lane_barmulti_add_segment(lane_barmulti *bm, const char *id,
                              lane_color color, const char *label)
{
    if (!bm || !id || barmulti_find(bm, id)) return -1;
    if (bm->nsegs == bm->cap) {
        int ncap = bm->cap ? bm->cap * 2 : 8;
        lane_barmulti_seg *ns = realloc(bm->segs,
                                        (size_t)ncap * sizeof *ns);
        if (!ns) return -1;
        bm->segs = ns;
        bm->cap = ncap;
    }
    lane_barmulti_seg *s = &bm->segs[bm->nsegs];
    memset(s, 0, sizeof *s);
    s->id = strdup(id);
    s->label = strdup(label ? label : "");
    if (!s->id || !s->label) {
        free(s->id);
        free(s->label);
        return -1;
    }
    s->color = color;
    s->pct = 0;
    bm->nsegs++;
    return 0;
}

int lane_barmulti_set(lane_barmulti *bm, const char *id, double pct,
                      const char *value_str, const lane_color *color)
{
    if (!bm) return -1;
    lane_barmulti_seg *s = barmulti_find(bm, id);
    if (!s) return -1;
    s->pct = pct;
    if (color) s->color = *color;
    if (value_str) {
        char *nv = strdup(value_str);
        if (!nv) return -1;
        free(s->value_str);
        s->value_str = nv;
    }
    return 0;
}

int lane_barmulti_count(const lane_barmulti *bm)
{
    return bm ? bm->nsegs : 0;
}

static void barmulti_text_for(lane_barmulti *bm, lane_barmulti_seg *s,
                              char *out, size_t outsz)
{
    if (s->value_str)
        snprintf(out, outsz, "%s  %s", s->label, s->value_str);
    else
        snprintf(out, outsz, "%s  ", s->label);
    if (!s->value_str) {
        size_t len = strlen(out);
        snprintf(out + len, outsz - len, bm->value_format, s->pct * 100);
    }
}

static void barmulti_draw_seg_text(lane_barmulti *bm, lane_barmulti_seg *s,
                                   lane_draw *d, double lx, double ly,
                                   double cw, double line_h)
{
    char text[192];
    barmulti_text_for(bm, s, text, sizeof text);
    cairo_save(d->cr);
    cairo_rectangle(d->cr, lx, ly, cw, line_h + 2);
    cairo_clip(d->cr);
    lane_draw_rounded_rect(d, lx, ly + (line_h - bm->legend_dot) / 2,
                           bm->legend_dot, bm->legend_dot, 2, s->color);
    lane_draw_text(d, lx + bm->legend_dot + 6, ly,
                   bm->legend_font, bm->legend_color, text);
    cairo_restore(d->cr);
}

void lane_barmulti_draw(lane_barmulti *bm, lane_draw *d,
                        double x, double y, double w, double h)
{
    if (!bm || !d || bm->nsegs == 0) return;

    double *pcts = malloc((size_t)bm->nsegs * sizeof *pcts);
    lane_color *colors = malloc((size_t)bm->nsegs * sizeof *colors);
    if (!pcts || !colors) {
        free(pcts);
        free(colors);
        return;
    }
    for (int i = 0; i < bm->nsegs; i++) {
        pcts[i] = bm->segs[i].pct;
        colors[i] = bm->segs[i].color;
    }
    lane_gstacked_bar(d, x, y, w, bm->bar_height, pcts, colors,
                      bm->nsegs, bm->bar_bg, bm->bar_radius);
    free(pcts);
    free(colors);

    double legend_y = y + bm->bar_height + 8;
    double avail_h = h - bm->bar_height - 8;
    if (avail_h <= 0) return;

    double line_h = 12;
    {
        double kw = 0, kh = 0;
        lane_draw_text_extent(d, bm->legend_font, "X", &kw, &kh);
        if (kh > 0) line_h = kh;
    }

    double natural[64];
    int n = bm->nsegs;
    int heap_natural = n > 64;
    double *natural_h = NULL;
    if (heap_natural) {
        natural_h = malloc((size_t)n * sizeof *natural_h);
        if (!natural_h) return;
    }
    for (int i = 0; i < n; i++) {
        char text[192];
        barmulti_text_for(bm, &bm->segs[i], text, sizeof text);
        double tw = 0;
        lane_draw_text_width(d, bm->legend_font, text, &tw);
        double val = tw + bm->legend_dot + 6 + 4;
        if (heap_natural) natural_h[i] = val;
        else natural[i] = val;
    }
    const double *nat = heap_natural ? natural_h : natural;

    int found = 0;
    int use_cols = 0;
    double col_w[64], col_x[64], use_gap_y = bm->legend_gap_y;
    int cols_max = bm->legend_cols > 64 ? 64 : bm->legend_cols;
    int cols_min = bm->legend_cols_min > 64 ? 64 : bm->legend_cols_min;
    if (cols_min < 1) cols_min = 1;

    for (int cols = cols_max; cols >= cols_min; cols--) {
        int rows = (n + cols - 1) / cols;
        double cw[64], cx[64];
        for (int c = 0; c < cols; c++) cw[c] = 0;
        for (int i = 0; i < n; i++) {
            int col = i % cols;
            if (nat[i] > cw[col]) cw[col] = nat[i];
        }
        double total_w = 0;
        for (int c = 0; c < cols; c++) total_w += cw[c];
        total_w += (double)(cols - 1) * bm->legend_gap_x;
        double needed_h = rows * line_h
            + (double)(rows - 1) * bm->legend_gap_y;

        if (total_w <= w && needed_h <= avail_h) {
            double extra_x = 0;
            if (cols > 1 && total_w < w)
                extra_x = (w - total_w) / (cols - 1);
            double cxacc = 0;
            for (int c = 0; c < cols; c++) {
                cx[c] = cxacc;
                cxacc += cw[c] + bm->legend_gap_x + extra_x;
            }
            double gap_y = bm->legend_gap_y;
            if (rows > 1 && needed_h < avail_h)
                gap_y = (avail_h - rows * line_h) / (rows - 1);
            use_cols = cols;
            use_gap_y = gap_y;
            for (int c = 0; c < cols; c++) {
                col_w[c] = cw[c];
                col_x[c] = cx[c];
            }
            found = 1;
            break;
        }
    }

    if (!found) {
        int cols = cols_min;
        use_cols = cols;
        use_gap_y = bm->legend_gap_y;
        for (int c = 0; c < cols; c++) {
            col_w[c] = w / cols;
            col_x[c] = c * (w / cols);
        }
    }

    for (int i = 0; i < n; i++) {
        int col = i % use_cols;
        int row = i / use_cols;
        double lx = x + col_x[col];
        double cwv = col_w[col];
        double ly = legend_y + row * (line_h + use_gap_y);
        barmulti_draw_seg_text(bm, &bm->segs[i], d, lx, ly, cwv, line_h);
    }

    free(natural_h);
}
