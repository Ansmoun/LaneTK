#ifndef LANE_LOGOUTBUTTON_H
#define LANE_LOGOUTBUTTON_H

#include "lane/widget.h"

typedef struct lane_logoutbutton lane_logoutbutton;

struct lane_logoutbutton {
    lane_widget *base;
    char *label;
    char *icon;
    cairo_surface_t *icon_light, *icon_dark;
    double icon_size, corner_radius;
    int wide;
    lane_color bg, hover_bg, fg, fg_dark, border;
    int has_border;
    char font[64];
    double hover_t;
    lane_widget_click_fn on_click;
    void *ud;
};

lane_logoutbutton *lane_logoutbutton_new(const char *label,
                                         const char *icon_path_light,
                                         const char *icon_path_dark,
                                         double width, double height);
void lane_logoutbutton_free(lane_logoutbutton *lb);

void lane_logoutbutton_set_wide(lane_logoutbutton *lb, int wide);
void lane_logoutbutton_set_colors(lane_logoutbutton *lb, lane_color bg,
                                  lane_color hover_bg, lane_color fg,
                                  lane_color fg_dark);
void lane_logoutbutton_set_border(lane_logoutbutton *lb,
                                  const lane_color *color);
void lane_logoutbutton_set_hover_t(lane_logoutbutton *lb, double t);
double lane_logoutbutton_hover_t(const lane_logoutbutton *lb);
int lane_logoutbutton_press(lane_logoutbutton *lb, double x, double y,
                            int button);
void lane_logoutbutton_draw(lane_logoutbutton *lb, lane_draw *d,
                            double x, double y);

#endif
