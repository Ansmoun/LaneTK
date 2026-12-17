#include "lane/datashow.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct lane_spark {
    lane_widget *base;
    double *vals;
    int cap, n;
    lane_color stroke, fill;
    int has_fill;
};

lane_spark *lane_spark_new(int capacity, lane_color stroke, lane_color fill)
{
    if (capacity < 2) capacity = 2;
    lane_spark *sp = calloc(1, sizeof *sp);
    if (!sp) return NULL;
    sp->base = lane_widget_new(NULL);
    if (!sp->base) { free(sp); return NULL; }
    sp->vals = malloc((size_t)capacity * sizeof *sp->vals);
    if (!sp->vals) { free(sp); return NULL; }
    sp->cap = capacity;
    sp->stroke = stroke;
    sp->fill = fill;
    sp->has_fill = 1;
    return sp;
}

static void sp_destroy(lane_widget *w) { (void)w; }

void lane_spark_free(lane_spark *sp)
{
    if (!sp) return;
    free(sp->vals);
    sp->base->destroy = sp_destroy;
    lane_widget_free(sp->base);
    free(sp);
}

void lane_spark_push(lane_spark *sp, double v)
{
    if (!sp) return;
    if (sp->n < sp->cap) {
        sp->vals[sp->n++] = v;
        return;
    }
    memmove(sp->vals, sp->vals + 1,
            (size_t)(sp->cap - 1) * sizeof *sp->vals);
    sp->vals[sp->cap - 1] = v;
}

int lane_spark_count(const lane_spark *sp) { return sp ? sp->n : 0; }

double lane_spark_last(const lane_spark *sp)
{
    return sp && sp->n > 0 ? sp->vals[sp->n - 1] : 0;
}

double lane_spark_min(const lane_spark *sp)
{
    if (!sp || sp->n == 0) return 0;
    double m = sp->vals[0];
    for (int i = 1; i < sp->n; i++)
        if (sp->vals[i] < m) m = sp->vals[i];
    return m;
}

double lane_spark_max(const lane_spark *sp)
{
    if (!sp || sp->n == 0) return 0;
    double m = sp->vals[0];
    for (int i = 1; i < sp->n; i++)
        if (sp->vals[i] > m) m = sp->vals[i];
    return m;
}

void lane_spark_draw(lane_spark *sp, lane_draw *d, double x, double y,
                     double w, double h)
{
    if (!sp || !d || sp->n < 2) return;
    double lo = lane_spark_min(sp), hi = lane_spark_max(sp);
    if (hi - lo < 1e-9) { lo -= 0.5; hi += 0.5; }
    double px = 0, py = 0;
    for (int i = 0; i < sp->n; i++) {
        double fx = x + (double)i / (double)(sp->n - 1) * w;
        double fy = y + h - (sp->vals[i] - lo) / (hi - lo) * h;
        if (i > 0)
            lane_draw_line(d, px, py, fx, fy, sp->stroke, 1.4);
        px = fx;
        py = fy;
    }
}

struct lane_ring {
    lane_widget *base;
    double pct;
    lane_color color;
};

lane_ring *lane_ring_new(double pct, lane_color color)
{
    lane_ring *r = calloc(1, sizeof *r);
    if (!r) return NULL;
    r->base = lane_widget_new(NULL);
    if (!r->base) { free(r); return NULL; }
    r->pct = pct;
    r->color = color;
    return r;
}

static void ring_destroy(lane_widget *w) { (void)w; }

void lane_ring_free(lane_ring *r)
{
    if (!r) return;
    r->base->destroy = ring_destroy;
    lane_widget_free(r->base);
    free(r);
}

void lane_ring_set(lane_ring *r, double pct)
{
    if (!r) return;
    if (pct < 0) pct = 0;
    if (pct > 1) pct = 1;
    r->pct = pct;
}

void lane_ring_draw(lane_ring *r, lane_draw *d, double cx, double cy,
                    double radius, double thickness, const char *font_desc)
{
    if (!r || !d) return;
    lane_color track = lane_color_rgba(0.2, 0.22, 0.26, 1);
    double start = -M_PI / 2;
    double sweep = 2 * M_PI * r->pct;
    cairo_set_line_width(d->cr, thickness);
    cairo_set_source_rgba(d->cr, track.r, track.g, track.b, track.a);
    cairo_arc(d->cr, cx, cy, radius - thickness / 2, 0, 2 * M_PI);
    cairo_stroke(d->cr);
    cairo_set_source_rgba(d->cr, r->color.r, r->color.g, r->color.b,
                          r->color.a);
    cairo_arc(d->cr, cx, cy, radius - thickness / 2, start, start + sweep);
    cairo_stroke(d->cr);
    if (font_desc) {
        char txt[16];
        snprintf(txt, sizeof txt, "%.0f%%", r->pct * 100);
        double tw = 0, th = 0;
        lane_draw_text_extent(d, font_desc, txt, &tw, &th);
        lane_draw_text(d, cx - tw / 2, cy - th / 2, font_desc,
                       lane_color_rgba(0.9, 0.9, 0.9, 1), txt);
    }
}

struct lane_bignum {
    lane_widget *base;
    char font_desc[64];
    char value[64];
    char unit[32];
    lane_color color;
};

lane_bignum *lane_bignum_new(const char *font_desc, lane_color color)
{
    lane_bignum *bn = calloc(1, sizeof *bn);
    if (!bn) return NULL;
    bn->base = lane_widget_new(NULL);
    if (!bn->base) { free(bn); return NULL; }
    snprintf(bn->font_desc, sizeof bn->font_desc, "%s",
             font_desc && *font_desc ? font_desc : "DejaVu Sans 24");
    snprintf(bn->unit, sizeof bn->unit, " ");
    bn->color = color;
    return bn;
}

static void bn_destroy(lane_widget *w) { (void)w; }

void lane_bignum_free(lane_bignum *bn)
{
    if (!bn) return;
    bn->base->destroy = bn_destroy;
    lane_widget_free(bn->base);
    free(bn);
}

void lane_bignum_set(lane_bignum *bn, const char *value, const char *unit)
{
    if (!bn) return;
    snprintf(bn->value, sizeof bn->value, "%s", value ? value : "");
    snprintf(bn->unit, sizeof bn->unit, "%s", unit ? unit : "");
}

void lane_bignum_draw(lane_bignum *bn, lane_draw *d, double x, double y)
{
    if (!bn || !d) return;
    lane_draw_text(d, x, y, bn->font_desc, bn->color, bn->value);
    double tw = 0;
    lane_draw_text_width(d, bn->font_desc, bn->value, &tw);
    if (bn->unit[0] != ' ' || bn->unit[1] != '\0')
        lane_draw_text(d, x + tw + 6, y + 10, "DejaVu Sans 12",
                       lane_color_rgba(0.6, 0.6, 0.6, 1), bn->unit);
}

struct lane_pillbar {
    lane_widget *base;
    double *pcts;
    lane_color *colors;
    int n;
};

lane_pillbar *lane_pillbar_new(int npills)
{
    if (npills < 1) npills = 1;
    lane_pillbar *pb = calloc(1, sizeof *pb);
    if (!pb) return NULL;
    pb->base = lane_widget_new(NULL);
    if (!pb->base) { free(pb); return NULL; }
    pb->pcts = calloc((size_t)npills, sizeof *pb->pcts);
    pb->colors = calloc((size_t)npills, sizeof *pb->colors);
    if (!pb->pcts || !pb->colors) {
        free(pb->pcts);
        free(pb->colors);
        free(pb);
        return NULL;
    }
    pb->n = npills;
    return pb;
}

static void pb_destroy(lane_widget *w) { (void)w; }

void lane_pillbar_free(lane_pillbar *pb)
{
    if (!pb) return;
    free(pb->pcts);
    free(pb->colors);
    pb->base->destroy = pb_destroy;
    lane_widget_free(pb->base);
    free(pb);
}

void lane_pillbar_set(lane_pillbar *pb, int idx, double pct, lane_color c)
{
    if (!pb || idx < 0 || idx >= pb->n) return;
    if (pct < 0) pct = 0;
    if (pct > 1) pct = 1;
    pb->pcts[idx] = pct;
    pb->colors[idx] = c;
}

void lane_pillbar_draw(lane_pillbar *pb, lane_draw *d, double x, double y,
                       double w, double h, double gap)
{
    if (!pb || !d) return;
    double pw = (w - gap * (pb->n - 1)) / pb->n;
    for (int i = 0; i < pb->n; i++) {
        double px = x + i * (pw + gap);
        lane_color bgc = lane_color_rgba(0.18, 0.20, 0.24, 1);
        lane_draw_rect(d, px, y, pw, h, bgc);
        lane_color c = pb->colors[i];
        lane_draw_rect(d, px, y + h * (1 - pb->pcts[i]), pw,
                       h * pb->pcts[i], c);
    }
}

struct lane_stack {
    lane_widget *base;
    lane_widget **ws;
    int n, cap;
    int vis;
};

lane_stack *lane_stack_new(void)
{
    lane_stack *st = calloc(1, sizeof *st);
    if (!st) return NULL;
    st->base = lane_widget_new(NULL);
    if (!st->base) { free(st); return NULL; }
    return st;
}

static void st_destroy(lane_widget *w) { (void)w; }

void lane_stack_free(lane_stack *st)
{
    if (!st) return;
    free(st->ws);
    st->base->destroy = st_destroy;
    lane_widget_free(st->base);
    free(st);
}

void lane_stack_push(lane_stack *st, lane_widget *w)
{
    if (!st || !w) return;
    if (st->n == st->cap) {
        int nc = st->cap ? st->cap * 2 : 4;
        lane_widget **nw = realloc(st->ws, (size_t)nc * sizeof *nw);
        if (!nw) return;
        st->ws = nw;
        st->cap = nc;
    }
    st->ws[st->n++] = w;
    lane_widget_add_child(st->base, w);
}

int lane_stack_count(const lane_stack *st) { return st ? st->n : 0; }

int lane_stack_visible(const lane_stack *st) { return st ? st->vis : -1; }

void lane_stack_show(lane_stack *st, int index)
{
    if (!st || index < 0 || index >= st->n) return;
    st->vis = index;
    for (int i = 0; i < st->n; i++)
        st->ws[i]->visible = (i == index);
}

void lane_stack_draw(lane_stack *st, lane_draw *d, double x, double y,
                     double w, double h)
{
    if (!st || !d || st->vis < 0 || st->vis >= st->n) return;
    lane_widget *wv = st->ws[st->vis];
    wv->x = x;
    wv->y = y;
    wv->w = w;
    wv->h = h;
    lane_widget_render(wv, d);
}

typedef struct {
    char **cells;
    void *ud;
} table_row;

struct lane_table {
    lane_widget *base;
    int ncols;
    char **headers;
    table_row *rows;
    int nrows, cap;
    lane_table_free_fn row_free;
};

lane_table *lane_table_new(int ncols, const char *const *headers)
{
    if (ncols < 1) return NULL;
    lane_table *tb = calloc(1, sizeof *tb);
    if (!tb) return NULL;
    tb->base = lane_widget_new(NULL);
    if (!tb->base) { free(tb); return NULL; }
    tb->ncols = ncols;
    tb->headers = calloc((size_t)ncols, sizeof *tb->headers);
    if (!tb->headers) { free(tb); return NULL; }
    for (int i = 0; i < ncols; i++) {
        if (!headers || !headers[i]) { tb->headers[i] = NULL; continue; }
        char *dup = strdup(headers[i]);
        if (!dup) {
            for (int k = 0; k < i; k++) free(tb->headers[k]);
            free(tb->headers);
            lane_widget_free(tb->base);
            free(tb);
            return NULL;
        }
        tb->headers[i] = dup;
    }
    return tb;
}

static void tb_destroy(lane_widget *w)
{
    lane_table *tb = w ? w->ud : NULL;
    if (!tb) return;
    for (int i = 0; i < tb->nrows; i++) {
        for (int c = 0; c < tb->ncols; c++) free(tb->rows[i].cells[c]);
        free(tb->rows[i].cells);
        if (tb->row_free) tb->row_free(tb->rows[i].ud);
    }
    free(tb->rows);
    for (int c = 0; c < tb->ncols; c++) free(tb->headers[c]);
    free(tb->headers);
}

void lane_table_free(lane_table *tb)
{
    if (!tb) return;
    tb->base->destroy = tb_destroy;
    tb->base->ud = tb;
    lane_widget_free(tb->base);
    free(tb);
}

void lane_table_add_row(lane_table *tb, char **cells, void *ud)
{
    if (!tb || !cells) return;
    if (tb->nrows == tb->cap) {
        int nc = tb->cap ? tb->cap * 2 : 8;
        table_row *nr = realloc(tb->rows, (size_t)nc * sizeof *nr);
        if (!nr) return;
        tb->rows = nr;
        tb->cap = nc;
    }
    table_row *r = &tb->rows[tb->nrows];
    r->cells = calloc((size_t)tb->ncols, sizeof *r->cells);
    if (!r->cells) return;
    for (int c = 0; c < tb->ncols; c++) {
        if (!cells[c]) { r->cells[c] = NULL; continue; }
        char *dup = strdup(cells[c]);
        if (!dup) {
            for (int k = 0; k < c; k++) free(r->cells[k]);
            free(r->cells);
            return;
        }
        r->cells[c] = dup;
    }
    r->ud = ud;
    tb->nrows++;
}

int lane_table_nrows(const lane_table *tb) { return tb ? tb->nrows : 0; }

void *lane_table_row_ud(const lane_table *tb, int row)
{
    if (!tb || row < 0 || row >= tb->nrows) return NULL;
    return tb->rows[row].ud;
}

const char *lane_table_cell(const lane_table *tb, int row, int col)
{
    if (!tb || row < 0 || row >= tb->nrows || col < 0 || col >= tb->ncols)
        return NULL;
    return tb->rows[row].cells[col];
}

static int cmp_row(const lane_table *tb, const table_row *a,
                   const table_row *b, int col, int desc)
{
    const char *ca = col < tb->ncols ? a->cells[col] : NULL;
    const char *cb = col < tb->ncols ? b->cells[col] : NULL;
    if (!ca && !cb) return 0;
    if (!ca) return desc ? -1 : 1;
    if (!cb) return desc ? 1 : -1;
    char *endA, *endB;
    double na = strtod(ca, &endA);
    double nb = strtod(cb, &endB);
    int numeric = *endA == '\0' && *endB == '\0' && ca[0] != '\0' &&
                  cb[0] != '\0';
    int r = numeric ? (na < nb ? -1 : na > nb ? 1 : 0)
                    : strcmp(ca, cb);
    return desc ? -r : r;
}

void lane_table_sort(lane_table *tb, int col, int desc)
{
    if (!tb || tb->nrows < 2) return;
    for (int i = 1; i < tb->nrows; i++) {
        table_row key = tb->rows[i];
        int j = i - 1;
        while (j >= 0 && cmp_row(tb, &tb->rows[j], &key, col, desc) > 0) {
            tb->rows[j + 1] = tb->rows[j];
            j--;
        }
        tb->rows[j + 1] = key;
    }
}

void lane_table_draw(lane_table *tb, lane_draw *d, double x, double y,
                     double w, const double *col_w, double row_h,
                     const char *font_desc)
{
    if (!tb || !d) return;
    lane_color hdr = lane_color_rgba(0.16, 0.18, 0.22, 1);
    lane_color fg = lane_color_rgba(0.9, 0.9, 0.9, 1);
    lane_color muted = lane_color_rgba(0.55, 0.57, 0.6, 1);
    lane_color alt = lane_color_rgba(0.11, 0.13, 0.16, 1);
    double cw[16];
    double total = 0;
    for (int c = 0; c < tb->ncols && c < 16; c++) {
        cw[c] = col_w ? col_w[c] : w / tb->ncols;
        total += cw[c];
    }
    if (total > 0 && fabs(total - w) > 0.5) {
        for (int c = 0; c < tb->ncols && c < 16; c++) cw[c] *= w / total;
    }
    for (int c = 0; c < tb->ncols && c < 16; c++) {
        double cx = x;
        for (int k = 0; k < c; k++) cx += cw[k];
        if (tb->headers[c])
            lane_draw_text(d, cx + 6, y + (row_h - 12) / 2,
                           font_desc ?: "DejaVu Sans 11", muted,
                           tb->headers[c]);
    }
    for (int i = 0; i < tb->nrows; i++) {
        double ry = y + row_h * (i + 1);
        if (i % 2 == 1) lane_draw_rect(d, x, ry, w, row_h, alt);
        for (int c = 0; c < tb->ncols && c < 16; c++) {
            double cx = x;
            for (int k = 0; k < c; k++) cx += cw[k];
            if (tb->rows[i].cells[c])
                lane_draw_text(d, cx + 6, ry + (row_h - 12) / 2,
                               font_desc ?: "DejaVu Sans 11", fg,
                               tb->rows[i].cells[c]);
        }
    }
    lane_draw_rect(d, x, y, w, row_h, hdr);
    for (int c = 0; c < tb->ncols && c < 16; c++) {
        double cx = x;
        for (int k = 0; k < c; k++) cx += cw[k];
        if (tb->headers[c])
            lane_draw_text(d, cx + 6, y + (row_h - 12) / 2,
                           font_desc ?: "DejaVu Sans 11", muted,
                           tb->headers[c]);
    }
}
