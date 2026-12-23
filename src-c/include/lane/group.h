#ifndef LANE_GROUP_H
#define LANE_GROUP_H

#include "lane/widget.h"

typedef struct lane_group lane_group;

struct lane_group {
    lane_widget *base;
    int horizontal;
    double spacing, padding;
    double *weights;
    int capweights;
};

lane_group *lane_group_new(int horizontal, double spacing, double padding);
void lane_group_free(lane_group *g);
void lane_group_ask_min_max(lane_group *g, double minw, double minh,
                            double maxw, double maxh, double *out_minw,
                            double *out_minh, double *out_maxw,
                            double *out_maxh);

void lane_group_add(lane_group *g, lane_widget *child, double weight);
int lane_group_remove(lane_group *g, lane_widget *child);
void lane_group_clear(lane_group *g);
int lane_group_count(const lane_group *g);

void lane_group_layout(lane_group *g, double x0, double y0,
                       double x1, double y1);
void lane_group_draw(lane_group *g, lane_draw *d);

#endif
