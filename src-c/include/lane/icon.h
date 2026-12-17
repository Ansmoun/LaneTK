#ifndef LANE_ICON_H
#define LANE_ICON_H

#include "lane/text.h"

typedef struct lane_icon lane_icon;

struct lane_icon {
    lane_widget *base;
    char *path;
    cairo_surface_t *surface;
    double native_w, native_h;
    double width, height;
    int fit_contain;
    lane_color tint;
    int has_tint;
    lane_align halign;
    lane_valign valign;
};

lane_icon *lane_icon_new(const char *path, double width, double height);
void lane_icon_free(lane_icon *ic);

int lane_icon_set_path(lane_icon *ic, const char *path);
void lane_icon_set_size(lane_icon *ic, double width, double height);
void lane_icon_set_fit_contain(lane_icon *ic, int contain);
void lane_icon_set_tint(lane_icon *ic, const lane_color *c);
void lane_icon_set_tint_hex(lane_icon *ic, const char *hex);
void lane_icon_set_halign(lane_icon *ic, lane_align a);
void lane_icon_set_valign(lane_icon *ic, lane_valign a);
cairo_surface_t *lane_icon_surface(const lane_icon *ic);

void lane_icon_draw(lane_icon *ic, lane_draw *d,
                    double x, double y, double w, double h);

#endif
