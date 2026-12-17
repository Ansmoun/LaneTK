#include "lane/avatar.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

lane_avatar *lane_avatar_new(double size, const char *initial,
                             const char *image_path)
{
    lane_avatar *av = calloc(1, sizeof *av);
    if (!av) return NULL;
    av->base = lane_widget_new(NULL);
    if (!av->base) { free(av); return NULL; }
    av->base->cud = av;
    av->size = size > 0 ? size : 96;
    av->base->w = av->size;
    av->base->h = av->size;
    lane_avatar_set_initial(av, initial);
    av->accent = lane_color_rgba(0.0, 0.47, 0.83, 1.0);
    av->bg = lane_color_rgba(0.14, 0.14, 0.16, 1.0);
    av->ring_width = 2;
    av->font_scale = 0.42;
    if (image_path) lane_avatar_set_image(av, image_path);
    return av;
}

void lane_avatar_free(lane_avatar *av)
{
    if (!av) return;
    if (av->surface) cairo_surface_destroy(av->surface);
    if (av->base) {
        av->base->destroy = NULL;
        lane_widget_free(av->base);
    }
    free(av);
}

void lane_avatar_set_initial(lane_avatar *av, const char *initial)
{
    if (!av) return;
    const char *src = (initial && initial[0]) ? initial : "?";
    memset(av->initial, 0, sizeof av->initial);
    size_t n = strlen(src);
    size_t keep = n < sizeof av->initial - 1 ? n : sizeof av->initial - 1;
    memcpy(av->initial, src, keep);
    if (av->initial[0] >= 'a' && av->initial[0] <= 'z')
        av->initial[0] = (char)(av->initial[0] - 'a' + 'A');
}

int lane_avatar_set_image(lane_avatar *av, const char *path)
{
    if (!av) return -1;
    if (av->surface) {
        cairo_surface_destroy(av->surface);
        av->surface = NULL;
    }
    if (!path) return -1;
    av->surface = lane_draw_load_png(path);
    return av->surface ? 0 : -1;
}

void lane_avatar_set_accent(lane_avatar *av, lane_color c) { if (av) av->accent = c; }
void lane_avatar_set_bg(lane_avatar *av, lane_color c) { if (av) av->bg = c; }
void lane_avatar_set_ring_width(lane_avatar *av, double w)
{
    if (av && w >= 0) av->ring_width = w;
}

void lane_avatar_draw(lane_avatar *av, lane_draw *d, double x, double y)
{
    if (!av || !d) return;
    double s = av->size;
    double cx = x + s / 2.0;
    double cy = y + s / 2.0;
    double r = s / 2.0 - av->ring_width;

    lane_draw_circle(d, cx, cy, r + av->ring_width, av->accent);

    cairo_save(d->cr);
    lane_draw_circle_clip(d, cx, cy, r - 1);

    if (av->surface) {
        double nw = (double)cairo_image_surface_get_width(av->surface);
        double nh = (double)cairo_image_surface_get_height(av->surface);
        if (nw > 0 && nh > 0) {
            double target = (r - 1) * 2.0;
            double scale = target / nw > target / nh
                ? target / nw : target / nh;
            double dw = nw * scale;
            double dh = nh * scale;
            lane_draw_surface(d, av->surface, cx - dw / 2.0, cy - dh / 2.0,
                              dw, dh);
        }
    } else {
        lane_draw_rect(d, cx - r, cy - r, 2.0 * r, 2.0 * r, av->bg);
        double px = floor(r * av->font_scale * 2.0);
        char font[64];
        snprintf(font, sizeof font, "DejaVu Sans Bold %d", (int)px);
        double iw = 0, ih = 0;
        lane_draw_text_extent(d, font, av->initial, &iw, &ih);
        lane_draw_text(d, cx - iw / 2.0, cy - ih / 2.0, font,
                       lane_color_rgba(0.95, 0.95, 0.95, 1.0), av->initial);
    }
    cairo_restore(d->cr);
    cairo_new_path(d->cr);
}
