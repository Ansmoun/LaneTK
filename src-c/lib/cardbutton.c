#include "lane/cardbutton.h"
#include "lane/icons.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void cardbutton_destroy(lane_widget *w)
{
    lane_cardbutton *cb = w->cud;
    if (cb) {
        lane_cardbutton_free(cb);
        w->cud = NULL;
    }
}

lane_cardbutton *lane_cardbutton_new(const char *title,
                                     const char *subtitle,
                                     const char *icon_name,
                                     lane_widget_click_fn cb, void *ud)
{
    lane_cardbutton *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->base = lane_widget_new(NULL);
    if (!c->base) { free(c); return NULL; }
    c->base->cud = c;
    c->base->destroy = cardbutton_destroy;
    c->title = strdup(title ? title : "");
    c->subtitle = strdup(subtitle ? subtitle : "");
    if (!c->title || !c->subtitle) {
        c->base->destroy = NULL;
        lane_cardbutton_free(c);
        return NULL;
    }
    snprintf(c->font_title, sizeof c->font_title, "DejaVu Sans Bold 11");
    snprintf(c->font_sub, sizeof c->font_sub, "DejaVu Sans 9");
    c->icon_size = 48;
    c->corner_radius = 8;
    c->bg = lane_color_rgba(0x13 / 255.0, 0x17 / 255.0, 0x1f / 255.0, 1.0);
    c->hover_bg = lane_color_rgba(0x1a / 255.0, 0x1f / 255.0, 0x28 / 255.0,
                                  1.0);
    c->fg = lane_color_rgba(0xbf / 255.0, 0xbd / 255.0, 0xb6 / 255.0, 1.0);
    c->fg_dark = lane_color_rgba(0, 0, 0, 1.0);
    c->fg_sub = lane_color_rgba(0x56 / 255.0, 0x5b / 255.0, 0x66 / 255.0,
                                1.0);
    c->border = lane_color_rgba(0x24 / 255.0, 0x2a / 255.0, 0x35 / 255.0,
                                1.0);
    c->accent = lane_color_rgba(0xe6 / 255.0, 0xb4 / 255.0, 0x50 / 255.0,
                                1.0);
    c->base->w = 200;
    c->base->h = 110;
    c->base->min_w = c->base->max_w = c->base->w;
    c->base->min_h = c->base->max_h = c->base->h;
    c->on_click = cb;
    c->ud = ud;
    if (icon_name && icon_name[0])
        c->icon = lane_icons_resolve(icon_name, (int)c->icon_size);
    return c;
}

void lane_cardbutton_free(lane_cardbutton *cb)
{
    if (!cb) return;
    free(cb->title);
    free(cb->subtitle);
    if (cb->icon) cairo_surface_destroy(cb->icon);
    if (cb->base) {
        cb->base->destroy = NULL;
        lane_widget_free(cb->base);
    }
    free(cb);
}

void lane_cardbutton_set_selected(lane_cardbutton *cb, int v)
{
    if (cb) cb->selected = v;
}

void lane_cardbutton_set_hover_t(lane_cardbutton *cb, double t)
{
    if (!cb) return;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    cb->hover_t = t;
}

void lane_cardbutton_set_colors(lane_cardbutton *cb, lane_color bg,
                                lane_color hover_bg, lane_color fg,
                                lane_color fg_sub, lane_color border,
                                lane_color accent)
{
    if (!cb) return;
    cb->bg = bg;
    cb->hover_bg = hover_bg;
    cb->fg = fg;
    cb->fg_sub = fg_sub;
    cb->border = border;
    cb->accent = accent;
}

void lane_cardbutton_set_size(lane_cardbutton *cb, double w, double h)
{
    if (!cb) return;
    cb->base->w = w;
    cb->base->h = h;
    cb->base->min_w = cb->base->max_w = w;
    cb->base->min_h = cb->base->max_h = h;
}

int lane_cardbutton_press(lane_cardbutton *cb, double x, double y,
                          int button)
{
    if (!cb || button != 1) return 0;
    if (x < 0 || y < 0 || x >= cb->base->w || y >= cb->base->h) return 0;
    if (cb->on_click) cb->on_click(cb->base, x, y, cb->ud);
    return 1;
}

static double lerp(double a, double b, double t)
{
    return a + (b - a) * t;
}

static lane_color color_lerp(lane_color a, lane_color b, double t)
{
    lane_color out;
    out.r = lerp(a.r, b.r, t);
    out.g = lerp(a.g, b.g, t);
    out.b = lerp(a.b, b.b, t);
    out.a = lerp(a.a, b.a, t);
    return out;
}

void lane_cardbutton_draw(lane_cardbutton *cb, lane_draw *d)
{
    if (!cb || !d) return;
    double w = cb->base->w, h = cb->base->h;
    double t = cb->hover_t;
    double r = cb->corner_radius;

    lane_color bg = color_lerp(cb->bg, cb->hover_bg, t);
    lane_draw_rounded_rect(d, 0, 0, w, h, r, bg);

    if (cb->selected)
        lane_draw_rounded_rect_outline(d, 1, 1, w - 2, h - 2, r,
                                       cb->accent, 2.0);
    else
        lane_draw_rounded_rect_outline(d, 0.5, 0.5, w - 1, h - 1, r,
                                       cb->border, 1.0);

    lane_color fg = color_lerp(cb->fg, cb->fg_dark, t);
    lane_color sub = color_lerp(cb->fg_sub, cb->fg_dark, t);

    double tw = 0, th = 0, sw = 0, sh = 0;
    lane_draw_text_extent(d, cb->font_title, cb->title, &tw, &th);
    int has_sub = cb->subtitle[0] != '\0';
    if (has_sub)
        lane_draw_text_extent(d, cb->font_sub, cb->subtitle, &sw, &sh);

    double icon_sz = cb->icon_size;
    double gap1 = 6, gap2 = 3;
    double block_h = icon_sz + gap1 + th;
    if (has_sub) block_h += gap2 + sh;
    double start_y = (h - block_h) / 2;

    if (cb->icon)
        lane_draw_surface_tinted(d, cb->icon, (w - icon_sz) / 2, start_y,
                                 icon_sz, icon_sz, fg);

    double ty = start_y + icon_sz + gap1;
    lane_draw_text(d, (w - tw) / 2, ty, cb->font_title, fg, cb->title);

    if (has_sub) {
        double sy = ty + th + gap2;
        lane_draw_text(d, (w - sw) / 2, sy, cb->font_sub, sub,
                       cb->subtitle);
    }
}
