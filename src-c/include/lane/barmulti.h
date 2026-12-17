#ifndef LANE_BARMULTI_H
#define LANE_BARMULTI_H

#include "lane/widget.h"

typedef struct {
    char *id;
    char *label;
    lane_color color;
    double pct;
    char *value_str;
} lane_barmulti_seg;

typedef struct lane_barmulti lane_barmulti;

struct lane_barmulti {
    lane_widget *base;
    lane_barmulti_seg *segs;
    int nsegs, cap;
    double bar_height, bar_radius;
    lane_color bar_bg;
    int legend_cols, legend_cols_min;
    double legend_gap_y, legend_gap_x, legend_dot;
    char legend_font[64];
    lane_color legend_color;
    char value_format[32];
};

lane_barmulti *lane_barmulti_new(int legend_cols, double bar_height);
void lane_barmulti_free(lane_barmulti *bm);

int lane_barmulti_add_segment(lane_barmulti *bm, const char *id,
                              lane_color color, const char *label);
int lane_barmulti_set(lane_barmulti *bm, const char *id, double pct,
                      const char *value_str, const lane_color *color);
int lane_barmulti_count(const lane_barmulti *bm);

void lane_barmulti_draw(lane_barmulti *bm, lane_draw *d,
                        double x, double y, double w, double h);

#endif
