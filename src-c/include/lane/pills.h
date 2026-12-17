#ifndef LANE_PILLS_H
#define LANE_PILLS_H

#include "lane/widget.h"

typedef struct {
    char *id;
    char *text;
    lane_color color;
    int has_color;
    double text_w, text_h, w, h, x, y;
} lane_pill;

typedef struct lane_pills lane_pills;

struct lane_pills {
    lane_widget *base;
    lane_pill *items;
    int nitems, cap;
    double gap, pad_x, pad_y, radius;
    int has_radius;
    char font[64];
    lane_color text_color;
    double min_w, min_h;
};

lane_pills *lane_pills_new(double gap, double pad_x, double pad_y);
void lane_pills_free(lane_pills *p);

int lane_pills_add(lane_pills *p, const char *id, const char *text,
                   const lane_color *color);
int lane_pills_set(lane_pills *p, const char *id, const char *text,
                   lane_draw *d);
int lane_pills_set_color(lane_pills *p, const char *id,
                         const lane_color *color);
int lane_pills_count(const lane_pills *p);

void lane_pills_measure(lane_pills *p, lane_draw *d);
void lane_pills_layout(lane_pills *p, double x, double y, double w, double h);
void lane_pills_draw(lane_pills *p, lane_draw *d);

#endif
