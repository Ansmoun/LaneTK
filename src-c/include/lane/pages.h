#ifndef LANE_PAGES_H
#define LANE_PAGES_H

#include "lane/widget.h"

typedef struct lane_pages lane_pages;

typedef struct {
    char *name;
    lane_widget *widget;
} lane_pages_page;

struct lane_pages {
    lane_widget *base;
    lane_pages_page *pages;
    int npages, cap;
    int active;
};

lane_pages *lane_pages_new(void);
void lane_pages_free(lane_pages *st);
int lane_pages_add(lane_pages *st, const char *name, lane_widget *widget);
int lane_pages_remove(lane_pages *st, const char *name);
int lane_pages_set_active(lane_pages *st, const char *name);
const char *lane_pages_get_active(const lane_pages *st);
lane_widget *lane_pages_get(lane_pages *st, const char *name);
void lane_pages_ask_min_max(lane_pages *st, double minw, double minh,
                            double maxw, double maxh, double *out_minw,
                            double *out_minh, double *out_maxw,
                            double *out_maxh);
void lane_pages_layout(lane_pages *st, double x0, double y0,
                       double x1, double y1);

#endif
