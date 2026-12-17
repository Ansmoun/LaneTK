#ifndef LANE_BUTTON_H
#define LANE_BUTTON_H

#include <cairo.h>
#include "lane/draw.h"
#include "lane/widget.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lane_button lane_button;

struct lane_button {
    lane_widget *base;
    char *text;
    char font[64];
    double padding_x, padding_y;
    double corner_radius;
    int flat;
    lane_color color_normal, color_hover, color_pressed;
    lane_color color_border, color_text;
    int has_border;
    cairo_surface_t *icon;
    double icon_size, icon_gap;
    double text_w, text_h;
    int hover, pressed;
    lane_widget_click_fn on_click;
    void *ud;
};

lane_button *lane_button_new(const char *text, const char *font_desc,
                             lane_widget_click_fn cb, void *ud);
void lane_button_free(lane_button *b);
void lane_button_set_text(lane_button *b, const char *text);
void lane_button_measure(lane_button *b, lane_draw *d);
void lane_button_set_padding(lane_button *b, double px, double py);
void lane_button_set_corner_radius(lane_button *b, double r);
void lane_button_set_flat(lane_button *b, int flat);
void lane_button_set_colors(lane_button *b, lane_color normal,
                            lane_color hover, lane_color pressed,
                            lane_color border, lane_color text);
void lane_button_set_icon(lane_button *b, cairo_surface_t *icon,
                          double size, double gap);
void lane_button_set_hover(lane_button *b, int hover);
void lane_button_set_pressed(lane_button *b, int pressed);
int lane_button_press(lane_button *b, double x, double y, int button);
void lane_button_draw(lane_button *b, lane_draw *d);

#ifdef __cplusplus
}
#endif

#endif
