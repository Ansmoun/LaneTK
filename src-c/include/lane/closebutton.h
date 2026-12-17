#ifndef LANE_CLOSEBUTTON_H
#define LANE_CLOSEBUTTON_H

#include "lane/widget.h"

typedef struct lane_closebutton lane_closebutton;

struct lane_closebutton {
    lane_widget *base;
    double size, corner_radius;
    lane_color color, color_hover, color_pressed;
    lane_color color_hover_bg, color_pressed_bg;
    int hover, pressed;
    lane_widget_click_fn on_click;
    void *ud;
};

lane_closebutton *lane_closebutton_new(double size,
                                       lane_widget_click_fn on_click,
                                       void *ud);
void lane_closebutton_free(lane_closebutton *cb);

void lane_closebutton_set_hover(lane_closebutton *cb, int hover);
void lane_closebutton_set_pressed(lane_closebutton *cb, int pressed);
int lane_closebutton_press(lane_closebutton *cb, double x, double y,
                           int button);
void lane_closebutton_draw(lane_closebutton *cb, lane_draw *d,
                           double x, double y);

#endif
