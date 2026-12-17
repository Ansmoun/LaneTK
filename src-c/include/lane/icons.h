#ifndef LANE_ICONS_H
#define LANE_ICONS_H

#include <cairo/cairo.h>

int lane_icons_set_theme(const char *theme_name);
const char *lane_icons_theme(void);
const char *lane_icons_find_path(const char *name, int size);
cairo_surface_t *lane_icons_resolve(const char *name, int size);
void lane_icons_clear_cache(void);
int lane_icons_cache_size(void);

#endif
