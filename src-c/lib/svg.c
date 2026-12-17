#include "lane/svg.h"
#include "lane/log.h"

#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

typedef struct resvg_tree resvg_tree;
typedef struct { double width, height; } resvg_size;
typedef struct { double a, b, c, d, e, f; } resvg_transform;

static pthread_once_t lane_svg_once = PTHREAD_ONCE_INIT;
static int lane_svg_ok = 0;

static int32_t (*lane_svg_parse_file)(const char *, resvg_tree **);
static void (*lane_svg_tree_destroy)(resvg_tree *);
static resvg_size (*lane_svg_get_size)(const resvg_tree *);
static resvg_transform (*lane_svg_transform_identity)(void);
static void (*lane_svg_render)(const resvg_tree *, resvg_transform,
                               uint32_t, uint32_t, uint8_t *);

static void lane_svg_load(void)
{
    static const char *cands[] = {
        "libresvg.so", "libresvg.so.0.48", "libresvg.so.0", NULL,
    };
    void *h = NULL;
    for (int i = 0; cands[i] && !h; i++)
        h = dlopen(cands[i], RTLD_NOW | RTLD_LOCAL);
    if (!h) return;

    lane_svg_parse_file = dlsym(h, "resvg_parse_tree_from_file");
    lane_svg_tree_destroy = dlsym(h, "resvg_tree_destroy");
    lane_svg_get_size = dlsym(h, "resvg_get_size");
    lane_svg_transform_identity = dlsym(h, "resvg_transform_identity");
    lane_svg_render = dlsym(h, "resvg_render");

    if (!lane_svg_parse_file || !lane_svg_tree_destroy ||
        !lane_svg_get_size || !lane_svg_render) {
        LANE_LOGW("svg", "libresvg sin símbolos esperados (C API nueva); "
                        "render SVG deshabilitado");
        return;
    }
    lane_svg_ok = 1;
}

int lane_svg_available(void)
{
    pthread_once(&lane_svg_once, lane_svg_load);
    return lane_svg_ok;
}

cairo_surface_t *lane_svg_render_file(const char *path,
                                      double box_w, double box_h)
{
    if (!lane_svg_available() || !path || box_w < 1 || box_h < 1)
        return NULL;

    resvg_tree *tree = NULL;
    if (lane_svg_parse_file(path, &tree) != 0 || !tree) {
        LANE_LOGW("svg", "parse fallo: %s", path);
        return NULL;
    }

    resvg_size sz = { 0, 0 };
    sz = lane_svg_get_size(tree);
    double iw = sz.width > 0 ? sz.width : box_w;
    double ih = sz.height > 0 ? sz.height : box_h;

    double scale = fmin(box_w / iw, box_h / ih);
    if (scale > 8.0) scale = 8.0;
    if (scale <= 0) scale = 1.0;

    int w = (int)(iw * scale);
    int h = (int)(ih * scale);
    if (w < 1 || h < 1) {
        lane_svg_tree_destroy(tree);
        return NULL;
    }

    uint8_t *rgba = calloc((size_t)w * 4, (size_t)h);
    if (!rgba) {
        lane_svg_tree_destroy(tree);
        return NULL;
    }

    resvg_transform t = { 0 };
    if (lane_svg_transform_identity) t = lane_svg_transform_identity();
    t.a = scale;
    t.d = scale;
    lane_svg_render(tree, t, (uint32_t)w, (uint32_t)h, rgba);
    lane_svg_tree_destroy(tree);

    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    if (cairo_surface_status(surf) != CAIRO_STATUS_SUCCESS) {
        free(rgba);
        cairo_surface_destroy(surf);
        return NULL;
    }
    unsigned char *data = cairo_image_surface_get_data(surf);
    int stride = cairo_image_surface_get_stride(surf);
    for (int y = 0; y < h; y++) {
        const uint8_t *src = rgba + (size_t)y * w * 4;
        uint8_t *dst = data + (size_t)y * stride;
        for (int x = 0; x < w; x++) {
            uint8_t r = src[x * 4], g = src[x * 4 + 1];
            uint8_t b = src[x * 4 + 2], a = src[x * 4 + 3];
            dst[x * 4] = b;
            dst[x * 4 + 1] = g;
            dst[x * 4 + 2] = r;
            dst[x * 4 + 3] = a;
        }
    }
    cairo_surface_mark_dirty(surf);
    free(rgba);
    return surf;
}
