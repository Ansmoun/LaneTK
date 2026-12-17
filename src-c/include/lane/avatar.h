#ifndef LANE_AVATAR_H
#define LANE_AVATAR_H

#include "lane/widget.h"

typedef struct lane_avatar lane_avatar;

struct lane_avatar {
    lane_widget *base;
    double size;
    char initial[8];
    lane_color accent;
    lane_color bg;
    double ring_width;
    double font_scale;
    cairo_surface_t *surface;
};

lane_avatar *lane_avatar_new(double size, const char *initial,
                             const char *image_path);
void lane_avatar_free(lane_avatar *av);

void lane_avatar_set_initial(lane_avatar *av, const char *initial);
int lane_avatar_set_image(lane_avatar *av, const char *path);
void lane_avatar_set_accent(lane_avatar *av, lane_color c);
void lane_avatar_set_bg(lane_avatar *av, lane_color c);
void lane_avatar_set_ring_width(lane_avatar *av, double w);

void lane_avatar_draw(lane_avatar *av, lane_draw *d,
                      double x, double y);

#endif
