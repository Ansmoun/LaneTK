#ifndef LANE_DUALSPARK_H
#define LANE_DUALSPARK_H

#include "lane/widget.h"
#include "lane/dataviz.h"

typedef struct lane_dualspark lane_dualspark;

struct lane_dualspark {
    lane_widget *base;
    lane_history history_a, history_b;
    lane_color color_a, color_b;
    int fill_a, fill_b;
    int auto_max;
    double min_v, max_v;
    int has_min_v, has_max_v;
    double floor_max;
    double axis_width;
    char axis_format[32];
    int grid;
    int samples;
    double alpha, reveal, tail, scroll;
};

lane_dualspark *lane_dualspark_new(int samples);
void lane_dualspark_free(lane_dualspark *ds);

void lane_dualspark_set_colors(lane_dualspark *ds, lane_color a, lane_color b,
                               int fill_a, int fill_b);
void lane_dualspark_set_range(lane_dualspark *ds, double vmin, double vmax,
                              int has_min, int has_max);
void lane_dualspark_set_floor_max(lane_dualspark *ds, double floor_max);
void lane_dualspark_set_axis(lane_dualspark *ds, double width,
                             const char *format, int grid);
void lane_dualspark_push_a(lane_dualspark *ds, double v);
void lane_dualspark_push_b(lane_dualspark *ds, double v);
void lane_dualspark_clear(lane_dualspark *ds);
void lane_dualspark_set_anim(lane_dualspark *ds, double alpha,
                             double reveal, double tail, double scroll);

void lane_dualspark_draw(lane_dualspark *ds, lane_draw *d,
                         double x, double y, double w, double h);

#endif
