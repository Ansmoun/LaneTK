#ifndef LANE_DRAW_H
#define LANE_DRAW_H

#include <stddef.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xcb.h>
#include <pango/pango-layout.h>
#include "lane/xwin.h"

typedef struct {
    double r, g, b, a;
} lane_color;

typedef struct {
    cairo_surface_t *surface;
    cairo_t *cr;
    PangoLayout *layout;
    int w, h;
} lane_draw;

int lane_color_parse(lane_color *c, const char *hex);
lane_color lane_color_rgba(double r, double g, double b, double a);

int lane_draw_init_image(lane_draw *d, int w, int h);
void lane_draw_setup_pango(lane_draw *d);
int lane_draw_init_xcb(lane_draw *d, lane_xwin *w);
void lane_draw_finish(lane_draw *d);
void lane_draw_flush_xcb(lane_draw *d);
int lane_draw_write_png(cairo_surface_t *surface, const char *path);
int lane_draw_escape(const char *text, char *out, size_t outsz);
int lane_draw_html_entities(const char *text, char *out, size_t outsz);

void lane_draw_clear(lane_draw *d, lane_color c);
void lane_draw_rect(lane_draw *d, double x, double y, double w, double h, lane_color c);
void lane_draw_rect_outline(lane_draw *d, double x, double y, double w, double h, lane_color c, double lw);
void lane_draw_rounded_rect(lane_draw *d, double x, double y, double w, double h, double r, lane_color c);
void lane_draw_rounded_rect_outline(lane_draw *d, double x, double y, double w, double h, double r, lane_color c, double lw);
void lane_draw_line(lane_draw *d, double x1, double y1, double x2, double y2, lane_color c, double lw);
void lane_draw_surface(lane_draw *d, cairo_surface_t *s,
                       double x, double y, double dw, double dh);

void lane_draw_set_font(lane_draw *d, const char *font_desc);
void lane_draw_text(lane_draw *d, double x, double y, const char *font_desc, lane_color c, const char *text);
void lane_draw_text_extent(lane_draw *d, const char *font_desc, const char *text, double *w, double *h);
void lane_draw_text_width(lane_draw *d, const char *font_desc, const char *text, double *w);
void lane_draw_text_ex(lane_draw *d, double x, double y, const char *font_desc,
                       lane_color c, const char *text, int markup,
                       double wrap_width);
void lane_draw_text_extent_ex(lane_draw *d, const char *font_desc,
                              const char *text, int markup,
                              double *w, double *h);

void lane_draw_surface_tinted(lane_draw *d, cairo_surface_t *s,
                              double x, double y, double dw, double dh,
                              lane_color tint);
void lane_draw_circle(lane_draw *d, double cx, double cy, double r, lane_color c);
void lane_draw_circle_clip(lane_draw *d, double cx, double cy, double r);
cairo_surface_t *lane_draw_load_png(const char *path);

#endif
