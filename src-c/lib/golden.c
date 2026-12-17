#include "lane/golden.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int lane_golden_check(cairo_surface_t *surface, const char *dir, const char *name, int *diff_out)
{
    if (diff_out) *diff_out = -1;

    char path[1024];
    snprintf(path, sizeof path, "%s/%s.png", dir, name);

    cairo_surface_flush(surface);
    if (surface && cairo_surface_get_type(surface) != CAIRO_SURFACE_TYPE_IMAGE) return -1;

    if (getenv("LANE_GOLDEN_UPDATE")) {
        if (cairo_surface_write_to_png(surface, path) != CAIRO_STATUS_SUCCESS) return -1;
        if (diff_out) *diff_out = 0;
        return 0;
    }

    cairo_surface_t *ref = cairo_image_surface_create_from_png(path);
    if (cairo_surface_status(ref) != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "golden: falta referencia %s (correr con LANE_GOLDEN_UPDATE=1)\n", path);
        cairo_surface_destroy(ref);
        return -1;
    }

    int w1 = cairo_image_surface_get_width(surface);
    int h1 = cairo_image_surface_get_height(surface);
    int w2 = cairo_image_surface_get_width(ref);
    int h2 = cairo_image_surface_get_height(ref);
    if (w1 != w2 || h1 != h2) {
        fprintf(stderr, "golden: tamaño %dx%d != ref %dx%d (%s)\n", w1, h1, w2, h2, name);
        cairo_surface_destroy(ref);
        return 1;
    }

    const unsigned char *d1 = cairo_image_surface_get_data(surface);
    const unsigned char *d2 = cairo_image_surface_get_data(ref);
    int stride1 = cairo_image_surface_get_stride(surface);
    int stride2 = cairo_image_surface_get_stride(ref);

    int diff = 0;
    for (int y = 0; y < h1; y++) {
        const unsigned char *r1 = d1 + (size_t)y * stride1;
        const unsigned char *r2 = d2 + (size_t)y * stride2;
        for (int x = 0; x < w1 * 4; x++)
            if (r1[x] != r2[x]) diff++;
    }
    cairo_surface_destroy(ref);

    if (diff_out) *diff_out = diff;
    if (diff > 0)
        fprintf(stderr, "golden: %s difiere en %d bytes\n", name, diff);
    return diff > 0 ? 1 : 0;
}
