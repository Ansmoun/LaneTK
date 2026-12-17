#include "lane/closebutton.h"

#include <stdlib.h>
#include <string.h>

lane_closebutton *lane_closebutton_new(double size,
                                       lane_widget_click_fn on_click,
                                       void *ud)
{
    lane_closebutton *cb = calloc(1, sizeof *cb);
    if (!cb) return NULL;
    cb->base = lane_widget_new(NULL);
    if (!cb->base) { free(cb); return NULL; }
    cb->base->cud = cb;
    cb->size = size > 0 ? size : 24;
    cb->base->w = cb->size;
    cb->base->h = cb->size;
    cb->base->min_w = cb->base->max_w = cb->size;
    cb->base->min_h = cb->base->max_h = cb->size;
    cb->color = lane_color_rgba(0.65, 0.65, 0.70, 1.0);
    cb->color_hover = lane_color_rgba(0.95, 0.95, 0.95, 1.0);
    cb->color_pressed = lane_color_rgba(1.0, 1.0, 1.0, 1.0);
    cb->color_hover_bg = lane_color_rgba(0x7a / 255.0, 0x30 / 255.0,
                                         0x30 / 255.0, 1.0);
    cb->color_pressed_bg = lane_color_rgba(0xa0 / 255.0, 0x40 / 255.0,
                                           0x40 / 255.0, 1.0);
    cb->corner_radius = 4;
    cb->on_click = on_click;
    cb->ud = ud;
    return cb;
}

void lane_closebutton_free(lane_closebutton *cb)
{
    if (!cb) return;
    if (cb->base) {
        cb->base->destroy = NULL;
        lane_widget_free(cb->base);
    }
    free(cb);
}

void lane_closebutton_set_hover(lane_closebutton *cb, int hover)
{
    if (cb) cb->hover = hover;
}

void lane_closebutton_set_pressed(lane_closebutton *cb, int pressed)
{
    if (cb) cb->pressed = pressed;
}

int lane_closebutton_press(lane_closebutton *cb, double x, double y,
                           int button)
{
    if (!cb || button != 1) return 0;
    if (x < 0 || y < 0 || x >= cb->size || y >= cb->size) return 0;
    if (cb->on_click) cb->on_click(cb->base, x, y, cb->ud);
    return 1;
}

void lane_closebutton_draw(lane_closebutton *cb, lane_draw *d,
                           double x, double y)
{
    if (!cb || !d) return;
    double s = cb->size;

    int draw_bg = cb->pressed || cb->hover;
    if (draw_bg) {
        lane_color bg = cb->pressed ? cb->color_pressed_bg
                                    : cb->color_hover_bg;
        lane_draw_rounded_rect(d, x, y, s, s, cb->corner_radius, bg);
    }

    lane_color c = cb->pressed ? cb->color_pressed
                 : cb->hover   ? cb->color_hover
                               : cb->color;
    double pad = s * 0.30;
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_set_line_width(d->cr, 1.6);
    cairo_move_to(d->cr, x + pad, y + pad);
    cairo_line_to(d->cr, x + s - pad, y + s - pad);
    cairo_stroke(d->cr);
    cairo_move_to(d->cr, x + s - pad, y + pad);
    cairo_line_to(d->cr, x + pad, y + s - pad);
    cairo_stroke(d->cr);
    cairo_new_path(d->cr);
}
