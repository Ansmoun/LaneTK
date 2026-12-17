#include "lane/dataviz.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int lane_history_init(lane_history *h, int size)
{
    if (!h || size < 1) return -1;
    h->data = calloc((size_t)size, sizeof *h->data);
    if (!h->data) return -1;
    h->size = size;
    h->count = 0;
    return 0;
}

void lane_history_free(lane_history *h)
{
    if (!h) return;
    free(h->data);
    h->data = NULL;
    h->size = 0;
    h->count = 0;
}

void lane_history_push(lane_history *h, double v)
{
    if (!h || !h->data) return;
    if (h->count < h->size) {
        h->data[h->count++] = v;
    } else {
        for (int i = 0; i < h->size - 1; i++)
            h->data[i] = h->data[i + 1];
        h->data[h->size - 1] = v;
    }
}

void lane_history_clear(lane_history *h)
{
    if (!h) return;
    h->count = 0;
}

static double clamp01(double v)
{
    if (v < 0) return 0;
    if (v > 1) return 1;
    return v;
}

void lane_gbar(lane_draw *d, double x, double y, double w, double h,
               double pct, lane_color fg, lane_color bg, double radius)
{
    if (!d) return;
    pct = clamp01(pct);
    if (radius <= 0) radius = h / 2;
    lane_draw_rounded_rect(d, x, y, w, h, radius, bg);
    if (pct > 0) {
        double fw = w * pct;
        double r = radius < fw / 2 ? radius : fw / 2;
        lane_draw_rounded_rect(d, x, y, fw, h, r, fg);
    }
}

void lane_gstacked_bar(lane_draw *d, double x, double y, double w, double h,
                       const double *pcts, const lane_color *colors,
                       int nsegs, lane_color bg, double radius)
{
    if (!d) return;
    if (radius <= 0) radius = h / 2;
    lane_draw_rounded_rect(d, x, y, w, h, radius, bg);

    double cx = x;
    for (int i = 0; i < nsegs; i++) {
        double pct = clamp01(pcts[i]);
        double sw = w * pct;
        if (sw > 0) {
            lane_draw_rect(d, cx, y, sw, h, colors[i]);
            cx += sw;
        }
    }

    if (radius > 0) {
        cairo_save(d->cr);
        cairo_new_path(d->cr);
        if (radius * 2.0 > w) radius = w / 2.0;
        if (radius * 2.0 > h) radius = h / 2.0;
        cairo_arc(d->cr, x + w - radius, y + radius, radius,
                  -1.5707963267948966, 0);
        cairo_arc(d->cr, x + w - radius, y + h - radius, radius,
                  0, 1.5707963267948966);
        cairo_arc(d->cr, x + radius, y + h - radius, radius,
                  1.5707963267948966, 3.14159265358979323846);
        cairo_arc(d->cr, x + radius, y + radius, radius,
                  3.14159265358979323846, 4.71238898038469);
        cairo_close_path(d->cr);
        cairo_clip(d->cr);
        cx = x;
        for (int i = 0; i < nsegs; i++) {
            double pct = clamp01(pcts[i]);
            double sw = w * pct;
            if (sw > 0) {
                lane_draw_rect(d, cx, y, sw, h, colors[i]);
                cx += sw;
            }
        }
        cairo_restore(d->cr);
    }
}

void lane_gsparkline(lane_draw *d, double x, double y, double w, double h,
                     const double *data, int n,
                     lane_color fg, int fill, double line_width,
                     double vmin, double vmax, int has_vmin, int has_vmax,
                     double alpha, double reveal, double tail, double scroll,
                     int size)
{
    if (!d || !data || n < 2) return;
    if (alpha < 0) alpha = 0;
    if (alpha > 1) alpha = 1;

    if (!has_vmin || !has_vmax) {
        double mn = data[0], mx = data[0];
        for (int i = 1; i < n; i++) {
            if (data[i] < mn) mn = data[i];
            if (data[i] > mx) mx = data[i];
        }
        if (!has_vmin) vmin = mn;
        if (!has_vmax) vmax = mx;
    }
    if (vmax == vmin) vmax = vmin + 1;

    if (size < 2) size = n;
    if (size < 2) size = 2;
    double dx = w / (size - 1);

    if (scroll < 0) scroll = 0;
    if (scroll > 1) scroll = 1;
    double dxs = dx * scroll;

    if (tail < 0) tail = 0;
    if (tail > 1) tail = 1;

    if (reveal <= 0) return;

    cairo_save(d->cr);
    if (reveal < 1) {
        cairo_rectangle(d->cr, x, y, w * reveal, h);
        cairo_clip(d->cr);
    }

    double last_x, last_y;
    {
        double x1 = x + (n - 2) * dx + dxs;
        double x2 = x + (n - 1) * dx + dxs;
        double t1 = (data[n - 2] - vmin) / (vmax - vmin);
        double t2 = (data[n - 1] - vmin) / (vmax - vmin);
        if (t1 < 0) t1 = 0;
        if (t1 > 1) t1 = 1;
        if (t2 < 0) t2 = 0;
        if (t2 > 1) t2 = 1;
        double y1 = y + h - t1 * h;
        double y2 = y + h - t2 * h;
        if (tail < 1) {
            last_x = x1 + (x2 - x1) * tail;
            last_y = y1 + (y2 - y1) * tail;
        } else {
            last_x = x2;
            last_y = y2;
        }
    }

    if (fill) {
        lane_color fc = fg;
        fc.a *= 0.18 * alpha;
        cairo_set_source_rgba(d->cr, fc.r, fc.g, fc.b, fc.a);
        cairo_new_path(d->cr);
        cairo_move_to(d->cr, x + dxs, y + h);
        double t = (data[0] - vmin) / (vmax - vmin);
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        cairo_line_to(d->cr, x + dxs, y + h - t * h);
        for (int i = 1; i < n - 1; i++) {
            t = (data[i] - vmin) / (vmax - vmin);
            if (t < 0) t = 0;
            if (t > 1) t = 1;
            cairo_line_to(d->cr, x + i * dx + dxs, y + h - t * h);
        }
        cairo_line_to(d->cr, last_x, last_y);
        cairo_line_to(d->cr, last_x, y + h);
        cairo_close_path(d->cr);
        cairo_fill(d->cr);
    }

    lane_color lc = fg;
    lc.a *= alpha;
    cairo_set_source_rgba(d->cr, lc.r, lc.g, lc.b, lc.a);
    cairo_set_line_width(d->cr, line_width);
    double t0 = (data[0] - vmin) / (vmax - vmin);
    if (t0 < 0) t0 = 0;
    if (t0 > 1) t0 = 1;
    cairo_move_to(d->cr, x + dxs, y + h - t0 * h);
    for (int i = 1; i < n - 1; i++) {
        double t = (data[i] - vmin) / (vmax - vmin);
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        cairo_line_to(d->cr, x + i * dx + dxs, y + h - t * h);
    }
    cairo_line_to(d->cr, last_x, last_y);
    cairo_stroke(d->cr);

    cairo_restore(d->cr);
}
