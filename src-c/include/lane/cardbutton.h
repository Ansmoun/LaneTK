#ifndef LANE_CARDBUTTON_H
#define LANE_CARDBUTTON_H

#include <cairo.h>
#include "lane/draw.h"
#include "lane/widget.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lane_cardbutton lane_cardbutton;

struct lane_cardbutton {
    lane_widget *base;
    char *title;
    char *subtitle;
    char font_title[64], font_sub[64];
    cairo_surface_t *icon;
    double icon_size;
    double corner_radius;
    lane_color bg, hover_bg, fg, fg_dark, fg_sub, border, accent;
    int selected;
    double hover_t;
    lane_widget_click_fn on_click;
    void *ud;
};

lane_cardbutton *lane_cardbutton_new(const char *title,
                                     const char *subtitle,
                                     const char *icon_name,
                                     lane_widget_click_fn cb, void *ud);
void lane_cardbutton_free(lane_cardbutton *cb);
void lane_cardbutton_set_selected(lane_cardbutton *cb, int v);
void lane_cardbutton_set_hover_t(lane_cardbutton *cb, double t);
void lane_cardbutton_set_colors(lane_cardbutton *cb, lane_color bg,
                                lane_color hover_bg, lane_color fg,
                                lane_color fg_sub, lane_color border,
                                lane_color accent);
void lane_cardbutton_set_size(lane_cardbutton *cb, double w, double h);
int lane_cardbutton_press(lane_cardbutton *cb, double x, double y,
                          int button);
void lane_cardbutton_draw(lane_cardbutton *cb, lane_draw *d);

#ifdef __cplusplus
}
#endif

#endif
