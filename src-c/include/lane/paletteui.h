#ifndef LANE_PALETTEUI_H
#define LANE_PALETTEUI_H

#include "lane/widget.h"
#include "lane/theme.h"

typedef void (*lane_palette_select_fn)(const char *name, void *ud);

typedef struct lane_palettepreview lane_palettepreview;

struct lane_palettepreview {
    lane_widget *base;
    char *path;
    char **keys;
    int nkeys, capkeys;
    double swatch_h, gap, corner_radius;
};

lane_palettepreview *lane_palettepreview_new(const char *path,
                                             double swatch_h);
void lane_palettepreview_free(lane_palettepreview *pp);
void lane_palettepreview_set_palette(lane_palettepreview *pp,
                                     const char *path);
void lane_palettepreview_set_keys(lane_palettepreview *pp,
                                  const char *const *keys, int n);
void lane_palettepreview_draw(lane_palettepreview *pp, lane_draw *d,
                              double x, double y, double w, double h);

typedef struct lane_palettepicker lane_palettepicker;

struct lane_palettepicker {
    lane_widget *base;
    char dir[256];
    char **names;
    int nnames, capnames;
    char **keys;
    int nkeys, capkeys;
    char *selected;
    double row_h, swatch_h, swatch_w, gap, corner_radius;
    lane_color bg_focus, fg;
    lane_palette_select_fn on_select;
    void *ud;
};

lane_palettepicker *lane_palettepicker_new(const char *dir, double row_h);
void lane_palettepicker_free(lane_palettepicker *pk);

void lane_palettepicker_set_names(lane_palettepicker *pk,
                                  const char *const *names, int n);
void lane_palettepicker_set_selected(lane_palettepicker *pk,
                                     const char *name);
const char *lane_palettepicker_selected(const lane_palettepicker *pk);
void lane_palettepicker_set_keys(lane_palettepicker *pk,
                                 const char *const *keys, int n);
void lane_palettepicker_set_colors(lane_palettepicker *pk,
                                   lane_color bg_focus, lane_color fg);
void lane_palettepicker_set_select_cb(lane_palettepicker *pk,
                                      lane_palette_select_fn cb, void *ud);
int lane_palettepicker_press(lane_palettepicker *pk, double my, int button);
int lane_palettepicker_count(const lane_palettepicker *pk);

void lane_palettepicker_draw(lane_palettepicker *pk, lane_draw *d,
                             double x, double y, double w);

#endif
