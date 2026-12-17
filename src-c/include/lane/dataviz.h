#ifndef LANE_DATAVIZ_H
#define LANE_DATAVIZ_H

#include "lane/draw.h"

typedef struct {
    double *data;
    int size, count;
} lane_history;

int lane_history_init(lane_history *h, int size);
void lane_history_free(lane_history *h);
void lane_history_push(lane_history *h, double v);
static inline int lane_history_count(const lane_history *h)
{
    return h ? h->count : 0;
}
static inline const double *lane_history_data(const lane_history *h)
{
    return h ? h->data : NULL;
}
void lane_history_clear(lane_history *h);

void lane_gbar(lane_draw *d, double x, double y, double w, double h,
               double pct, lane_color fg, lane_color bg, double radius);
void lane_gstacked_bar(lane_draw *d, double x, double y, double w, double h,
                       const double *pcts, const lane_color *colors,
                       int nsegs, lane_color bg, double radius);
void lane_gsparkline(lane_draw *d, double x, double y, double w, double h,
                     const double *data, int n,
                     lane_color fg, int fill, double line_width,
                     double vmin, double vmax, int has_vmin, int has_vmax,
                     double alpha, double reveal, double tail, double scroll,
                     int size);

#endif
