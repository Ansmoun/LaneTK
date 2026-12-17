#ifndef LANE_GOLDEN_H
#define LANE_GOLDEN_H

#include <cairo/cairo.h>

int lane_golden_check(cairo_surface_t *surface, const char *dir, const char *name, int *diff_out);

#endif
