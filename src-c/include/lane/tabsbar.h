#ifndef LANE_TABSBAR_H
#define LANE_TABSBAR_H

#include <cairo.h>
#include "lane/draw.h"
#include "lane/widget.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lane_tabsbar lane_tabsbar;
typedef struct lane_tabsbar_item lane_tabsbar_item;

typedef void (*lane_tabsbar_select_fn)(const char *id, void *ud);

struct lane_tabsbar {
    lane_widget *base;
    lane_tabsbar_item *items;
    int nitems;
    int cap;
    char *active_id;
    char *hover_id;
    int compact;
    double pad_x, pad_y, icon_size, gap, icon_text_gap;
    double radius;
    char font[64];
    lane_color active_bg, active_fg;
    lane_color inactive_bg, inactive_fg;
    lane_tabsbar_select_fn on_select;
    void *ud;
};

struct lane_tabsbar_item {
    char *id;
    char *label;
    cairo_surface_t *icon;
    double x, y, w, h;
    double text_w, text_h;
};

lane_tabsbar *lane_tabsbar_new(int compact);
void lane_tabsbar_free(lane_tabsbar *tb);
int lane_tabsbar_add(lane_tabsbar *tb, const char *id, const char *label,
                     const char *icon_name, lane_draw *d);
int lane_tabsbar_count(const lane_tabsbar *tb);
void lane_tabsbar_set_active(lane_tabsbar *tb, const char *id, lane_draw *d);
const char *lane_tabsbar_active(const lane_tabsbar *tb);
void lane_tabsbar_set_colors(lane_tabsbar *tb, lane_color active_bg,
                             lane_color active_fg, lane_color inactive_bg,
                             lane_color inactive_fg);
void lane_tabsbar_set_select_cb(lane_tabsbar *tb,
                                lane_tabsbar_select_fn cb, void *ud);
void lane_tabsbar_layout(lane_tabsbar *tb, double x, double y,
                         double w, double h);
void lane_tabsbar_draw(lane_tabsbar *tb, lane_draw *d);
int lane_tabsbar_press(lane_tabsbar *tb, double x, double y, int button);
void lane_tabsbar_hover(lane_tabsbar *tb, double x, double y);
void lane_tabsbar_leave(lane_tabsbar *tb);

#ifdef __cplusplus
}
#endif

#endif
