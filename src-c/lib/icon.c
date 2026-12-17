#include "lane/icon.h"

#include <stdlib.h>
#include <string.h>
#include "lane/svg.h"

static int ends_with_svg(const char *path)
{
    if (!path) return 0;
    size_t n = strlen(path);
    return n >= 4 && (path[n - 4] == '.' || path[n - 4] == 'S') &&
           (path[n - 3] | 32) == 's' && (path[n - 2] | 32) == 'v' &&
           (path[n - 1] | 32) == 'g';
}

lane_icon *lane_icon_new(const char *path, double width, double height)
{
    lane_icon *ic = calloc(1, sizeof *ic);
    if (!ic) return NULL;
    ic->base = lane_widget_new(NULL);
    if (!ic->base) { free(ic); return NULL; }
    ic->base->cud = ic;
    ic->width = width;
    ic->height = height;
    ic->halign = LANE_ALIGN_LEFT;
    ic->valign = LANE_VALIGN_CENTER;
    lane_icon_set_path(ic, path);
    if (width <= 0 || height <= 0) {
        if (ic->native_w > 0 && ic->native_h > 0) {
            if (width <= 0) ic->width = ic->native_w;
            if (height <= 0) ic->height = ic->native_h;
        } else {
            if (width <= 0) ic->width = 16;
            if (height <= 0) ic->height = 16;
        }
    }
    ic->base->w = ic->width;
    ic->base->h = ic->height;
    return ic;
}

void lane_icon_free(lane_icon *ic)
{
    if (!ic) return;
    free(ic->path);
    if (ic->surface) cairo_surface_destroy(ic->surface);
    if (ic->base) {
        ic->base->destroy = NULL;
        lane_widget_free(ic->base);
    }
    free(ic);
}

int lane_icon_set_path(lane_icon *ic, const char *path)
{
    if (!ic) return -1;
    free(ic->path);
    ic->path = path ? strdup(path) : NULL;
    if (ic->surface) {
        cairo_surface_destroy(ic->surface);
        ic->surface = NULL;
    }
    ic->native_w = 16;
    ic->native_h = 16;
    if (!ic->path) return -1;
    if (ends_with_svg(ic->path)) {
        double req_w = ic->width > 0 ? ic->width : 0;
        double req_h = ic->height > 0 ? ic->height : 0;
        ic->surface = lane_svg_render_file(ic->path, req_w, req_h);
    } else {
        ic->surface = lane_draw_load_png(ic->path);
    }
    if (ic->surface) {
        ic->native_w = (double)cairo_image_surface_get_width(ic->surface);
        ic->native_h = (double)cairo_image_surface_get_height(ic->surface);
        if (ic->native_w < 1) ic->native_w = 1;
        if (ic->native_h < 1) ic->native_h = 1;
        return 0;
    }
    return -1;
}

void lane_icon_set_size(lane_icon *ic, double width, double height)
{
    if (!ic) return;
    if (width > 0) ic->width = width;
    if (height > 0) ic->height = height;
    ic->base->w = ic->width;
    ic->base->h = ic->height;
}

void lane_icon_set_fit_contain(lane_icon *ic, int contain)
{
    if (!ic) return;
    ic->fit_contain = contain;
    if (contain) {
        ic->base->w = 0;
        ic->base->h = 0;
    } else {
        ic->base->w = ic->width;
        ic->base->h = ic->height;
    }
}

void lane_icon_set_tint(lane_icon *ic, const lane_color *c)
{
    if (!ic) return;
    if (!c) {
        ic->has_tint = 0;
        return;
    }
    ic->tint = *c;
    ic->has_tint = 1;
}

void lane_icon_set_tint_hex(lane_icon *ic, const char *hex)
{
    if (!ic) return;
    if (!hex) {
        ic->has_tint = 0;
        return;
    }
    if (lane_color_parse(&ic->tint, hex) == 0) ic->has_tint = 1;
}

void lane_icon_set_halign(lane_icon *ic, lane_align a) { if (ic) ic->halign = a; }
void lane_icon_set_valign(lane_icon *ic, lane_valign a) { if (ic) ic->valign = a; }
cairo_surface_t *lane_icon_surface(const lane_icon *ic)
{
    return ic ? ic->surface : NULL;
}

void lane_icon_draw(lane_icon *ic, lane_draw *d,
                    double x, double y, double w, double h)
{
    if (!ic || !d || !ic->surface) return;
    cairo_save(d->cr);
    cairo_rectangle(d->cr, x, y, w, h);
    cairo_clip(d->cr);

    double dw = ic->width, dh = ic->height;
    double px = x, py = y;
    if (ic->fit_contain) {
        double scale = (ic->native_w > 0 && ic->native_h > 0)
            ? (w / ic->native_w < h / ic->native_h
                   ? w / ic->native_w : h / ic->native_h)
            : 1.0;
        dw = ic->native_w * scale;
        dh = ic->native_h * scale;
        px = x + (w - dw) / 2.0;
        py = y + (h - dh) / 2.0;
    } else {
        if (ic->halign == LANE_ALIGN_CENTER) px = x + (w - dw) / 2.0;
        else if (ic->halign == LANE_ALIGN_RIGHT) px = x + w - dw;
        if (ic->valign == LANE_VALIGN_CENTER) py = y + (h - dh) / 2.0;
        else if (ic->valign == LANE_VALIGN_BOTTOM) py = y + h - dh;
    }

    if (ic->has_tint)
        lane_draw_surface_tinted(d, ic->surface, px, py, dw, dh, ic->tint);
    else
        lane_draw_surface(d, ic->surface, px, py, dw, dh);

    cairo_restore(d->cr);
}
