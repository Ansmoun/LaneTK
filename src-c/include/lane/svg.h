#ifndef LANE_SVG_H
#define LANE_SVG_H

#include <cairo/cairo.h>

int lane_svg_available(void);
cairo_surface_t *lane_svg_render_file(const char *path,
                                      double box_w, double box_h);

#endif
