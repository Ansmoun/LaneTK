#ifndef LANE_PILLROW_H
#define LANE_PILLROW_H

#include "lane/widget.h"

typedef struct {
    char *id;
    char *label;
    char *value;
    lane_color color;
    int has_color;
    double label_w, value_w, w, h, x, y;
} lane_pillrow_item;

typedef struct lane_pillrow lane_pillrow;

struct lane_pillrow {
    lane_widget *base;
    lane_pillrow_item *items;
    int nitems, cap;
    double gap, pad_x, pad_y, radius;
    char label_font[64], value_font[64];
    lane_color bg_color, label_color;
    lane_color default_value_color;
    double min_w, min_h;
    double x0, y0, x1, y1;
};

lane_pillrow *lane_pillrow_new(double gap, double pad_x, double pad_y);
void lane_pillrow_free(lane_pillrow *pr);

int lane_pillrow_add(lane_pillrow *pr, const char *id, const char *label,
                     const char *value, const lane_color *color);
int lane_pillrow_set(lane_pillrow *pr, const char *id, const char *value,
                     const lane_color *color, lane_draw *d);
int lane_pillrow_set_color(lane_pillrow *pr, const char *id,
                           const lane_color *color);
int lane_pillrow_count(const lane_pillrow *pr);

void lane_pillrow_measure(lane_pillrow *pr, lane_draw *d);
void lane_pillrow_layout(lane_pillrow *pr, double x, double y,
                         double w, double h);
void lane_pillrow_draw(lane_pillrow *pr, lane_draw *d);

#endif
