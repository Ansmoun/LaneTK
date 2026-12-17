#include "lane/button.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void button_destroy(lane_widget *w)
{
    lane_button *b = w->cud;
    if (b) {
        lane_button_free(b);
        w->cud = NULL;
    }
}

lane_button *lane_button_new(const char *text, const char *font_desc,
                             lane_widget_click_fn cb, void *ud)
{
    lane_button *b = calloc(1, sizeof *b);
    if (!b) return NULL;
    b->base = lane_widget_new(NULL);
    if (!b->base) { free(b); return NULL; }
    b->base->cud = b;
    b->base->destroy = button_destroy;
    b->text = strdup(text ? text : "Button");
    snprintf(b->font, sizeof b->font, "%s",
             font_desc ? font_desc : "DejaVu Sans Bold 12");
    b->padding_x = 16;
    b->padding_y = 8;
    b->corner_radius = 6;
    b->flat = 0;
    b->color_normal = lane_color_rgba(0.20, 0.20, 0.26, 1.0);
    b->color_hover = lane_color_rgba(0.28, 0.28, 0.36, 1.0);
    b->color_pressed = lane_color_rgba(0.14, 0.14, 0.20, 1.0);
    b->color_border = lane_color_rgba(0.45, 0.45, 0.55, 1.0);
    b->color_text = lane_color_rgba(0.95, 0.95, 0.95, 1.0);
    b->has_border = 1;
    b->icon_size = 12;
    b->icon_gap = 6;
    b->on_click = cb;
    b->ud = ud;
    return b;
}

void lane_button_free(lane_button *b)
{
    if (!b) return;
    free(b->text);
    if (b->icon) cairo_surface_destroy(b->icon);
    if (b->base) {
        b->base->destroy = NULL;
        lane_widget_free(b->base);
    }
    free(b);
}

void lane_button_measure(lane_button *b, lane_draw *d)
{
    if (!b || !d) return;
    lane_draw_text_extent(d, b->font, b->text, &b->text_w, &b->text_h);
    double icon_w = b->icon ? b->icon_size + b->icon_gap : 0;
    b->base->min_w = icon_w + b->text_w + b->padding_x * 2;
    b->base->min_h = b->text_h + b->padding_y * 2;
    if (b->icon && b->icon_size + b->padding_y * 2 > b->base->min_h)
        b->base->min_h = b->icon_size + b->padding_y * 2;
    b->base->max_w = b->base->min_w;
    b->base->max_h = b->base->min_h;
    if (b->base->w <= 0) b->base->w = b->base->min_w;
    if (b->base->h <= 0) b->base->h = b->base->min_h;
}

void lane_button_set_text(lane_button *b, const char *text)
{
    if (!b) return;
    free(b->text);
    b->text = strdup(text ? text : "");
    b->text_w = 0;
    b->text_h = 0;
}

void lane_button_set_padding(lane_button *b, double px, double py)
{
    if (!b) return;
    b->padding_x = px;
    b->padding_y = py;
    b->text_w = 0;
}

void lane_button_set_corner_radius(lane_button *b, double r)
{
    if (b) b->corner_radius = r;
}

void lane_button_set_flat(lane_button *b, int flat)
{
    if (!b) return;
    b->flat = flat;
    b->has_border = !flat;
}

void lane_button_set_colors(lane_button *b, lane_color normal,
                            lane_color hover, lane_color pressed,
                            lane_color border, lane_color text)
{
    if (!b) return;
    b->color_normal = normal;
    b->color_hover = hover;
    b->color_pressed = pressed;
    b->color_border = border;
    b->color_text = text;
    b->has_border = 1;
}

void lane_button_set_icon(lane_button *b, cairo_surface_t *icon,
                          double size, double gap)
{
    if (!b) return;
    if (b->icon) cairo_surface_destroy(b->icon);
    b->icon = icon;
    b->icon_size = size;
    b->icon_gap = gap;
    b->text_w = 0;
}

void lane_button_set_hover(lane_button *b, int hover)
{
    if (b) b->hover = hover;
}

void lane_button_set_pressed(lane_button *b, int pressed)
{
    if (b) b->pressed = pressed;
}

int lane_button_press(lane_button *b, double x, double y, int button)
{
    if (!b || button != 1) return 0;
    if (x < 0 || y < 0 || x >= b->base->w || y >= b->base->h) return 0;
    if (b->on_click) b->on_click(b->base, x, y, b->ud);
    return 1;
}

void lane_button_draw(lane_button *b, lane_draw *d)
{
    if (!b || !d) return;
    if (b->text_w <= 0) lane_button_measure(b, d);

    double w = b->base->w, h = b->base->h;
    lane_color bg = b->color_normal;
    int draw_bg;
    if (b->pressed) {
        bg = b->color_pressed;
        draw_bg = 1;
    } else if (b->hover) {
        bg = b->color_hover;
        draw_bg = 1;
    } else if (!b->flat) {
        draw_bg = 1;
    } else {
        draw_bg = !(b->color_normal.r == 0 && b->color_normal.g == 0 &&
                    b->color_normal.b == 0);
    }

    if (draw_bg)
        lane_draw_rounded_rect(d, 0, 0, w, h, b->corner_radius, bg);
    if (b->has_border)
        lane_draw_rounded_rect_outline(d, 0.5, 0.5, w - 1, h - 1,
                                       b->corner_radius, b->color_border,
                                       1.0);

    lane_color c = b->color_text;
    if (b->icon) {
        double total_w = b->icon_size + b->icon_gap + b->text_w;
        double ix = (w - total_w) / 2;
        double iy = (h - b->icon_size) / 2;
        lane_draw_surface_tinted(d, b->icon, ix, iy, b->icon_size,
                                 b->icon_size, c);
        lane_draw_text(d, ix + b->icon_size + b->icon_gap,
                       (h - b->text_h) / 2, b->font, c, b->text);
    } else {
        lane_draw_text(d, (w - b->text_w) / 2, (h - b->text_h) / 2,
                       b->font, c, b->text);
    }
}
