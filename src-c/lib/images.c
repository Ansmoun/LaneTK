#include "lane/images.h"
#include "lane/lru.h"
#include "lane/log.h"
#include "lane/svg.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IMAGES_DEFAULT_BUDGET (64LL * 1024 * 1024)

static lane_lru *images_lru;
static long long images_budget = IMAGES_DEFAULT_BUDGET;

static int has_suffix_ci(const char *s, const char *suf)
{
    if (!s) return 0;
    size_t sl = strlen(s), fl = strlen(suf);
    if (sl < fl) return 0;
    for (size_t i = 0; i < fl; i++) {
        char a = s[sl - fl + i], b = suf[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (a != b) return 0;
    }
    return 1;
}

static int is_svg(const char *path)
{
    return has_suffix_ci(path, ".svg") || has_suffix_ci(path, ".svgz");
}

cairo_surface_t *lane_images_decode(const char *path, char *err,
                                    size_t errsz)
{
    if (err && errsz) err[0] = '\0';
    if (!path || !*path) {
        snprintf(err, errsz, "path vacio");
        return NULL;
    }
    if (is_svg(path)) {
        cairo_surface_t *s = lane_svg_render_file(path, 0, 0);
        if (!s) snprintf(err, errsz, "resvg fallo: %.200s", path);
        return s;
    }
    if (has_suffix_ci(path, ".png")) {
        cairo_surface_t *s = cairo_image_surface_create_from_png(path);
        if (!s || cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
            if (s) cairo_surface_destroy(s);
            snprintf(err, errsz, "PNG ilegible: %.200s", path);
            return NULL;
        }
        return s;
    }
    snprintf(err, errsz,
             "formato sin soporte en el port (PNG/SVG): %.200s", path);
    return NULL;
}

cairo_surface_t *lane_images_decode_scaled(const char *path, double w,
                                           double h, char *err,
                                           size_t errsz)
{
    if (err && errsz) err[0] = '\0';
    if (w <= 0 || h <= 0) {
        snprintf(err, errsz, "rect invalido");
        return NULL;
    }
    cairo_surface_t *src = lane_images_decode(path, err, errsz);
    if (!src) return NULL;
    double w0 = (double)cairo_image_surface_get_width(src);
    double h0 = (double)cairo_image_surface_get_height(src);
    if (w0 < 1 || h0 < 1) {
        cairo_surface_destroy(src);
        snprintf(err, errsz, "surface con dimensiones invalidas");
        return NULL;
    }
    if (w0 <= w && h0 <= h) return src;
    double scale = w / w0 < h / h0 ? w / w0 : h / h0;
    int dw = (int)(w0 * scale + 0.5);
    int dh = (int)(h0 * scale + 0.5);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    cairo_surface_t *dst = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                                      dw, dh);
    if (!dst || cairo_surface_status(dst) != CAIRO_STATUS_SUCCESS) {
        if (dst) cairo_surface_destroy(dst);
        cairo_surface_destroy(src);
        snprintf(err, errsz, "cairo_image_surface_create fallo");
        return NULL;
    }
    cairo_t *cr = cairo_create(dst);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_scale(cr, scale, scale);
    cairo_set_source_surface(cr, src, 0, 0);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(src);
    return dst;
}

int lane_images_info(const char *path, int *w, int *h)
{
    if (!path || !w || !h) return -1;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    unsigned char head[24];
    size_t n = fread(head, 1, sizeof head, f);
    fclose(f);
    if (n < sizeof head) return -1;
    static const unsigned char sig[8] = { 0x89, 'P', 'N', 'G',
                                          '\r', '\n', 0x1a, '\n' };
    if (memcmp(head, sig, 8) != 0) return -1;
    if (memcmp(head + 12, "IHDR", 4) != 0) return -1;
    uint32_t iw = ((uint32_t)head[16] << 24) | ((uint32_t)head[17] << 16) |
                  ((uint32_t)head[18] << 8) | (uint32_t)head[19];
    uint32_t ih = ((uint32_t)head[20] << 24) | ((uint32_t)head[21] << 16) |
                  ((uint32_t)head[22] << 8) | (uint32_t)head[23];
    if (iw == 0 || ih == 0) return -1;
    *w = (int)iw;
    *h = (int)ih;
    return 0;
}

static void images_evict(const char *key, void *value, void *ud)
{
    (void)key;
    (void)ud;
    if (value) cairo_surface_destroy((cairo_surface_t *)value);
}

cairo_surface_t *lane_images_surface(const char *path, double w, double h,
                                     char *err, size_t errsz)
{
    char key[768];
    snprintf(key, sizeof key, "%.700s|%.0fx%.0f", path ? path : "", w, h);
    if (!images_lru) {
        images_lru = lane_lru_new(256, images_budget, images_evict, NULL);
        if (!images_lru) return NULL;
    }
    int found = 0;
    cairo_surface_t *hit = lane_lru_get(images_lru, key, &found);
    if (found) return hit;
    cairo_surface_t *s = lane_images_decode_scaled(path, w, h, err, errsz);
    if (!s) return NULL;
    long long bytes = (long long)cairo_image_surface_get_width(s) *
                      (long long)cairo_image_surface_get_height(s) * 4LL;
    lane_lru_put(images_lru, key, s, bytes);
    return s;
}

void lane_images_configure(long long budget_bytes)
{
    images_budget = budget_bytes > 0 ? budget_bytes : IMAGES_DEFAULT_BUDGET;
    if (images_lru) {
        lane_lru_free(images_lru);
        images_lru = NULL;
    }
}

void lane_images_clear(void)
{
    if (images_lru) lane_lru_clear(images_lru);
}

void lane_images_stats(long long *bytes, int *items, long long *evictions)
{
    lane_lru_stats st;
    lane_lru_get_stats(images_lru, &st);
    if (bytes) *bytes = st.bytes;
    if (items) *items = st.items;
    if (evictions) *evictions = st.evictions;
}
