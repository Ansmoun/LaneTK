#include "lane/logoutbutton.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

lane_logoutbutton *lane_logoutbutton_new(const char *label,
                                         const char *icon_path_light,
                                         const char *icon_path_dark,
                                         double width, double height)
{
    lane_logoutbutton *lb = calloc(1, sizeof *lb);
    if (!lb) return NULL;
    lb->base = lane_widget_new(NULL);
    if (!lb->base) { free(lb); return NULL; }
    lb->base->cud = lb;
    lb->label = strdup(label ? label : "");
    lb->icon = NULL;
    if (icon_path_light)
        lb->icon_light = lane_draw_load_png(icon_path_light);
    if (icon_path_dark)
        lb->icon_dark = lane_draw_load_png(icon_path_dark);
    lb->icon_size = 44;
    lb->corner_radius = 6;
    lb->wide = 0;
    lb->base->w = width > 0 ? width : 120;
    lb->base->h = height > 0 ? height : 120;
    lb->base->min_w = lb->base->max_w = lb->base->w;
    lb->base->min_h = lb->base->max_h = lb->base->h;
    snprintf(lb->font, sizeof lb->font, "DejaVu Sans 10");
    lb->bg = lane_color_rgba(0x11 / 255.0, 0x11 / 255.0, 0x11 / 255.0, 1.0);
    lb->hover_bg = lane_color_rgba(0x88 / 255.0, 0x88 / 255.0, 0x88 / 255.0, 1.0);
    lb->fg = lane_color_rgba(0xeb / 255.0, 0xdb / 255.0, 0xb2 / 255.0, 1.0);
    lb->fg_dark = lane_color_rgba(0, 0, 0, 1.0);
    lb->hover_t = 0;
    return lb;
}

void lane_logoutbutton_free(lane_logoutbutton *lb)
{
    if (!lb) return;
    free(lb->label);
    free(lb->icon);
    if (lb->icon_light) cairo_surface_destroy(lb->icon_light);
    if (lb->icon_dark) cairo_surface_destroy(lb->icon_dark);
    if (lb->base) {
        lb->base->destroy = NULL;
        lane_widget_free(lb->base);
    }
    free(lb);
}

void lane_logoutbutton_set_wide(lane_logoutbutton *lb, int wide)
{
    if (lb) lb->wide = wide;
}

void lane_logoutbutton_set_colors(lane_logoutbutton *lb, lane_color bg,
                                  lane_color hover_bg, lane_color fg,
                                  lane_color fg_dark)
{
    if (!lb) return;
    lb->bg = bg;
    lb->hover_bg = hover_bg;
    lb->fg = fg;
    lb->fg_dark = fg_dark;
}

void lane_logoutbutton_set_border(lane_logoutbutton *lb,
                                  const lane_color *color)
{
    if (!lb) return;
    if (!color) {
        lb->has_border = 0;
        return;
    }
    lb->border = *color;
    lb->has_border = 1;
}

void lane_logoutbutton_set_hover_t(lane_logoutbutton *lb, double t)
{
    if (!lb) return;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    lb->hover_t = t;
}

double lane_logoutbutton_hover_t(const lane_logoutbutton *lb)
{
    return lb ? lb->hover_t : 0;
}

int lane_logoutbutton_press(lane_logoutbutton *lb, double x, double y,
                            int button)
{
    if (!lb || button != 1) return 0;
    (void)x;
    (void)y;
    if (lb->on_click) lb->on_click(lb->base, x, y, lb->ud);
    return 1;
}

void lane_logoutbutton_draw(lane_logoutbutton *lb, lane_draw *d,
                            double x, double y)
{
    if (!lb || !d) return;
    double w = lb->base->w, h = lb->base->h;
    double t = lb->hover_t;
    double r = lb->corner_radius;

    lane_color bg = lb->bg;
    bg.r += (lb->hover_bg.r - bg.r) * t;
    bg.g += (lb->hover_bg.g - bg.g) * t;
    bg.b += (lb->hover_bg.b - bg.b) * t;
    lane_draw_rounded_rect(d, x, y, w, h, r, bg);

    if (lb->has_border)
        lane_draw_rounded_rect_outline(d, x + 0.5, y + 0.5, w - 1, h - 1,
                                       r, lb->border, 1);

    lane_color fg = lb->fg;
    fg.r += (lb->fg_dark.r - fg.r) * t;
    fg.g += (lb->fg_dark.g - fg.g) * t;
    fg.b += (lb->fg_dark.b - fg.b) * t;

    cairo_surface_t *surface = (t >= 0.5) ? lb->icon_dark : lb->icon_light;
    double lw = 0, lh = 0;
    lane_draw_text_extent(d, lb->font, lb->label, &lw, &lh);
    double iw = lb->icon_size, ih = lb->icon_size;

    if (lb->wide) {
        double gap = 14;
        double total = iw + gap + lw;
        double sx = x + (w - total) / 2;
        if (surface)
            lane_draw_surface(d, surface, sx, y + (h - ih) / 2, iw, ih);
        lane_draw_text(d, sx + iw + gap, y + (h - lh) / 2,
                       lb->font, fg, lb->label);
    } else {
        double gap = 8;
        double block_h = ih + gap + lh;
        double by = y + (h - block_h) / 2;
        if (surface)
            lane_draw_surface(d, surface, x + (w - iw) / 2, by, iw, ih);
        lane_draw_text(d, x + (w - lw) / 2, by + ih + gap,
                       lb->font, fg, lb->label);
    }
}
