#include "lane/group.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static void group_layout_adapter(lane_widget *w, double x0, double y0,
                                 double x1, double y1)
{
    lane_group *g = w->cud;
    if (g) lane_group_layout(g, x0, y0, x1, y1);
}

static void group_measure_adapter(const lane_widget *w, double minw,
                                  double minh, double maxw, double maxh,
                                  double *out_minw, double *out_minh,
                                  double *out_maxw, double *out_maxh)
{
    lane_group *g = w->cud;
    if (g) lane_group_ask_min_max(g, minw, minh, maxw, maxh,
                                  out_minw, out_minh, out_maxw, out_maxh);
}

lane_group *lane_group_new(int horizontal, double spacing, double padding)
{
    lane_group *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->base = lane_widget_new(NULL);
    if (!g->base) { free(g); return NULL; }
    g->base->cud = g;
    g->base->layout = group_layout_adapter;
    g->base->measure = group_measure_adapter;
    g->horizontal = horizontal;
    g->spacing = spacing > 0 ? spacing : 0;
    g->padding = padding > 0 ? padding : 0;
    return g;
}

void lane_group_free(lane_group *g)
{
    if (!g) return;
    free(g->weights);
    if (g->base) {
        g->base->destroy = NULL;
        lane_widget_free(g->base);
    }
    free(g);
}

static void group_weights_set(lane_group *g, int idx, double weight)
{
    if (idx >= g->capweights) {
        int ncap = g->capweights ? g->capweights * 2 : 8;
        double *nw = realloc(g->weights, (size_t)ncap * sizeof *nw);
        if (!nw) return;
        g->weights = nw;
        g->capweights = ncap;
    }
    g->weights[idx] = weight;
}

void lane_group_add(lane_group *g, lane_widget *child, double weight)
{
    if (!g || !child) return;
    lane_widget_add_child(g->base, child);
    group_weights_set(g, g->base->nchildren - 1,
                      weight > 0 ? weight : 0);
}

int lane_group_remove(lane_group *g, lane_widget *child)
{
    if (!g || !child) return 0;
    lane_widget *base = g->base;
    for (int i = 0; i < base->nchildren; i++) {
        if (base->children[i] != child) continue;
        for (int j = i; j < base->nchildren - 1; j++) {
            base->children[j] = base->children[j + 1];
            if (j + 1 < g->capweights)
                g->weights[j] = g->weights[j + 1];
        }
        base->nchildren--;
        child->parent = NULL;
        return 1;
    }
    return 0;
}

void lane_group_clear(lane_group *g)
{
    if (!g) return;
    for (int i = 0; i < g->base->nchildren; i++)
        g->base->children[i]->parent = NULL;
    g->base->nchildren = 0;
}

int lane_group_count(const lane_group *g)
{
    return g && g->base ? g->base->nchildren : 0;
}

void lane_group_ask_min_max(lane_group *g, double minw, double minh,
                            double maxw, double maxh, double *out_minw,
                            double *out_minh, double *out_maxw,
                            double *out_maxh)
{
    if (!g || !g->base) return;
    double sum_min_w = 0, sum_min_h = 0;
    double sum_max_w = 0, sum_max_h = 0;
    double peak_min_w = 0, peak_min_h = 0;
    double peak_max_w = 0, peak_max_h = 0;
    int n = g->base->nchildren;

    for (int i = 0; i < n; i++) {
        double nw, nh, xw, xh;
        lane_widget_ask_min_max(g->base->children[i], 0, 0, 0, 0,
                                &nw, &nh, &xw, &xh);
        sum_min_w += nw;
        sum_min_h += nh;
        sum_max_w += xw;
        sum_max_h += xh;
        if (nw > peak_min_w) peak_min_w = nw;
        if (nh > peak_min_h) peak_min_h = nh;
        if (xw > peak_max_w) peak_max_w = xw;
        if (xh > peak_max_h) peak_max_h = xh;
    }

    double gaps = (n > 1 ? n - 1 : 0) * g->spacing;
    double pad2 = g->padding * 2;
    double rminw, rminh, rmaxw, rmaxh;
    if (g->horizontal) {
        rminw = minw + sum_min_w + gaps + pad2;
        rminh = minh > peak_min_h + pad2 ? minh : peak_min_h + pad2;
        rmaxw = maxw + sum_max_w + gaps + pad2;
        rmaxh = maxh > peak_max_h + pad2 ? maxh : peak_max_h + pad2;
    } else {
        rminw = minw > peak_min_w + pad2 ? minw : peak_min_w + pad2;
        rminh = minh + sum_min_h + gaps + pad2;
        rmaxw = maxw > peak_max_w + pad2 ? maxw : peak_max_w + pad2;
        rmaxh = maxh + sum_max_h + gaps + pad2;
    }
    if (out_minw) *out_minw = rminw;
    if (out_minh) *out_minh = rminh;
    if (out_maxw) *out_maxw = rmaxw;
    if (out_maxh) *out_maxh = rmaxh;
}

void lane_group_layout(lane_group *g, double x0, double y0,
                       double x1, double y1)
{
    if (!g) return;
    lane_widget *base = g->base;
    base->x = x0;
    base->y = y0;
    base->w = x1 - x0;
    base->h = y1 - y0;

    int n = base->nchildren;
    if (n == 0) return;

    double px0 = x0 + g->padding;
    double py0 = y0 + g->padding;
    double px1 = x1 - g->padding;
    double py1 = y1 - g->padding;

    double gaps = (n > 1 ? n - 1 : 0) * g->spacing;

    double mins_s[64], maxs_s[64], rigid_s[64], sizes_s[64];
    double *minsv = mins_s, *maxsv = maxs_s, *rigidv = rigid_s;
    double *sizes_p = sizes_s;
    double *heap = NULL;
    if (n > 64) {
        heap = malloc((size_t)n * 4 * sizeof(double));
        if (!heap) return;
        minsv = heap;
        maxsv = heap + n;
        rigidv = heap + 2 * n;
        sizes_p = heap + 3 * n;
    }

    double total_min = 0, total_min_rigid = 0, total_min_flex = 0;
    double total_weight = 0;
    for (int i = 0; i < n; i++) {
        lane_widget *c = base->children[i];
        double cminw, cminh, cmaxw, cmaxh;
        lane_widget_ask_min_max(c, 0, 0, 0, 0,
                                &cminw, &cminh, &cmaxw, &cmaxh);
        double cmin = g->horizontal ? cminw : cminh;
        double cmax = g->horizontal ? cmaxw : cmaxh;
        minsv[i] = cmin;
        maxsv[i] = cmax;
        rigidv[i] = (cmax <= cmin);
        total_min += cmin;
        if (cmax <= cmin) total_min_rigid += cmin;
        else total_min_flex += cmin;
        double w = i < g->capweights ? g->weights[i] : 1;
        if (w < 0) w = 0;
        if (w > 0) total_weight += w;
    }

    double available = (g->horizontal ? px1 - px0 : py1 - py0) - gaps;
    int any_weight = total_weight > 0;

    if (available >= total_min) {
        double extra = available - total_min;
        if (any_weight && extra > 0) {
            for (int i = 0; i < n; i++) {
                double w = i < g->capweights ? g->weights[i] : 1;
                if (w < 0) w = 0;
                if (w > 0)
                    sizes_p[i] = minsv[i] + floor(extra * w / total_weight);
                else
                    sizes_p[i] = minsv[i];
            }
        } else {
            for (int i = 0; i < n; i++) sizes_p[i] = minsv[i];
        }
    } else if (available >= total_min_rigid) {
        double flex_avail = available - total_min_rigid;
        double scale = total_min_flex > 0 ? flex_avail / total_min_flex : 0;
        for (int i = 0; i < n; i++) {
            if (rigidv[i]) sizes_p[i] = minsv[i];
            else {
                double s = floor(minsv[i] * scale);
                sizes_p[i] = s > 0 ? s : 0;
            }
        }
    } else {
        double scale = total_min > 0 ? available / total_min : 0;
        for (int i = 0; i < n; i++) {
            double s = floor(minsv[i] * scale);
            sizes_p[i] = s > 0 ? s : 0;
        }
    }

    if (g->horizontal) {
        double cx = px0;
        for (int i = 0; i < n; i++) {
            lane_widget *c = base->children[i];
            double right = cx + sizes_p[i];
            lane_widget_layout(c, cx, py0, right, py1);
            cx = right + g->spacing;
        }
    } else {
        double cy = py0;
        for (int i = 0; i < n; i++) {
            lane_widget *c = base->children[i];
            double bottom = cy + sizes_p[i];
            lane_widget_layout(c, px0, cy, px1, bottom);
            cy = bottom + g->spacing;
        }
    }

    if (sizes_p != sizes_s) free(heap);
}

void lane_group_draw(lane_group *g, lane_draw *d)
{
    if (!g || !d) return;
    lane_widget *base = g->base;
    for (int i = 0; i < base->nchildren; i++) {
        lane_widget *c = base->children[i];
        if (c->visible && c->draw) c->draw(c, d);
    }
}
