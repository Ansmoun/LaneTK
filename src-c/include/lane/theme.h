#ifndef LANE_THEME_H
#define LANE_THEME_H

#include "lane/draw.h"

#define LANE_THEME_NKEYS 24

typedef struct {
    char name[64];
    char keys[LANE_THEME_NKEYS][24];
    char vals[LANE_THEME_NKEYS][16];
    int nkeys;
} lane_palette;

typedef void (*lane_theme_watch_fn)(void *ud);

lane_palette *lane_palette_load(const char *path);
lane_palette *lane_palette_parse(const char *text);
void lane_palette_free(lane_palette *p);
const char *lane_palette_get(const lane_palette *p, const char *key);
lane_color lane_palette_color(const lane_palette *p, const char *key,
                              lane_color fallback);
const char *lane_palette_name(const lane_palette *p);

lane_palette *lane_theme_current(void);
int lane_theme_load(const char *path_or_name);
int lane_theme_reload(void);
void lane_theme_watch(lane_theme_watch_fn cb, void *ud);
void lane_theme_unwatch(lane_theme_watch_fn cb);

const char *lane_theme_search_dir(void);
int lane_theme_set_search_dir(const char *dir);

#endif
