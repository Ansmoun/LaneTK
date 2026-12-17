#ifndef LANE_GALLERY_H
#define LANE_GALLERY_H

#include "lane/widget.h"

typedef void (*lane_gallery_select_fn)(const char *path, void *ud);

typedef struct {
    char *path;
    char *thumb;
    cairo_surface_t *surface;
} lane_gallery_item;

typedef struct lane_gallery lane_gallery;

struct lane_gallery {
    lane_widget *base;
    lane_gallery_item *items;
    int nitems, cap;
    double item_size, gap;
    int cols;
    char *selected;
    int hover_idx;
    lane_color accent, bg_focus, bg_card;
    lane_gallery_select_fn on_select;
    void *ud;
};

lane_gallery *lane_gallery_new(double item_size, double gap);
void lane_gallery_free(lane_gallery *g);

int lane_gallery_add(lane_gallery *g, const char *path,
                     const char *thumb);
void lane_gallery_clear(lane_gallery *g);
int lane_gallery_count(const lane_gallery *g);
void lane_gallery_set_selected(lane_gallery *g, const char *path);
const char *lane_gallery_selected(const lane_gallery *g);
void lane_gallery_set_colors(lane_gallery *g, lane_color accent,
                             lane_color bg_focus, lane_color bg_card);
void lane_gallery_set_select_cb(lane_gallery *g,
                                lane_gallery_select_fn cb, void *ud);

int lane_gallery_index_at(lane_gallery *g, double mx, double my);
void lane_gallery_set_hover(lane_gallery *g, int idx);
void lane_gallery_click(lane_gallery *g, int idx);

void lane_gallery_layout(lane_gallery *g, double x, double y, double w);
void lane_gallery_draw(lane_gallery *g, lane_draw *d);

#endif
