#include "lane/gallery.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

lane_gallery *lane_gallery_new(double item_size, double gap)
{
    lane_gallery *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->base = lane_widget_new(NULL);
    if (!g->base) { free(g); return NULL; }
    g->base->cud = g;
    g->item_size = item_size > 0 ? item_size : 110;
    g->gap = gap > 0 ? gap : 6;
    g->cols = 1;
    g->hover_idx = -1;
    g->base->min_w = g->base->max_w = g->item_size;
    g->base->min_h = g->base->max_h = g->item_size;
    g->accent = lane_color_rgba(0.36, 0.50, 0.72, 1.0);
    g->bg_focus = lane_color_rgba(0.22, 0.24, 0.30, 1.0);
    g->bg_card = lane_color_rgba(0.17, 0.17, 0.21, 1.0);
    return g;
}

void lane_gallery_free(lane_gallery *g)
{
    if (!g) return;
    lane_gallery_clear(g);
    free(g->items);
    free(g->selected);
    if (g->base) {
        g->base->destroy = NULL;
        lane_widget_free(g->base);
    }
    free(g);
}

void lane_gallery_clear(lane_gallery *g)
{
    if (!g) return;
    for (int i = 0; i < g->nitems; i++) {
        free(g->items[i].path);
        free(g->items[i].thumb);
        if (g->items[i].surface)
            cairo_surface_destroy(g->items[i].surface);
    }
    g->nitems = 0;
    g->hover_idx = -1;
}

int lane_gallery_add(lane_gallery *g, const char *path, const char *thumb)
{
    if (!g || !path) return -1;
    if (g->nitems == g->cap) {
        int ncap = g->cap ? g->cap * 2 : 16;
        lane_gallery_item *ni = realloc(g->items,
                                        (size_t)ncap * sizeof *ni);
        if (!ni) return -1;
        g->items = ni;
        g->cap = ncap;
    }
    lane_gallery_item *it = &g->items[g->nitems];
    memset(it, 0, sizeof *it);
    it->path = strdup(path);
    it->thumb = thumb ? strdup(thumb) : NULL;
    if (!it->path || (thumb && !it->thumb)) {
        free(it->path);
        free(it->thumb);
        return -1;
    }
    g->nitems++;
    return 0;
}

int lane_gallery_count(const lane_gallery *g)
{
    return g ? g->nitems : 0;
}

void lane_gallery_set_selected(lane_gallery *g, const char *path)
{
    if (!g) return;
    free(g->selected);
    g->selected = path ? strdup(path) : NULL;
}

const char *lane_gallery_selected(const lane_gallery *g)
{
    return g ? g->selected : NULL;
}

void lane_gallery_set_colors(lane_gallery *g, lane_color accent,
                             lane_color bg_focus, lane_color bg_card)
{
    if (!g) return;
    g->accent = accent;
    g->bg_focus = bg_focus;
    g->bg_card = bg_card;
}

void lane_gallery_set_select_cb(lane_gallery *g,
                                lane_gallery_select_fn cb, void *ud)
{
    if (!g) return;
    g->on_select = cb;
    g->ud = ud;
}

void lane_gallery_layout(lane_gallery *g, double x, double y, double w)
{
    if (!g) return;
    g->base->x = x;
    g->base->y = y;
    g->base->w = w;
    double eff_w = w > 0 ? w : g->item_size;
    double step = g->item_size + g->gap;
    g->cols = (int)((eff_w + g->gap) / step);
    if (g->cols < 1) g->cols = 1;
    int rows = (g->nitems + g->cols - 1) / g->cols;
    if (rows < 1) rows = 1;
    double h = rows * g->item_size + (double)(rows - 1) * g->gap;
    g->base->h = h;
    g->base->min_h = h;
    g->base->max_h = h;
}

int lane_gallery_index_at(lane_gallery *g, double mx, double my)
{
    if (!g || g->cols < 1) return -1;
    double step = g->item_size + g->gap;
    int col = (int)floor(mx / step);
    int row = (int)floor(my / step);
    if (col < 0 || col >= g->cols) return -1;
    if (row < 0) return -1;
    int i = row * g->cols + col;
    if (i >= g->nitems) return -1;
    double gx = mx - col * step;
    double gy = my - row * step;
    if (gx >= g->item_size || gy >= g->item_size) return -1;
    return i;
}

void lane_gallery_set_hover(lane_gallery *g, int idx)
{
    if (g) g->hover_idx = idx;
}

void lane_gallery_click(lane_gallery *g, int idx)
{
    if (!g || idx < 0 || idx >= g->nitems) return;
    lane_gallery_set_selected(g, g->items[idx].path);
    if (g->on_select) g->on_select(g->items[idx].path, g->ud);
}

void lane_gallery_draw(lane_gallery *g, lane_draw *d)
{
    if (!g || !d) return;
    for (int i = 0; i < g->nitems; i++) {
        lane_gallery_item *it = &g->items[i];
        int col = i % g->cols;
        int row = i / g->cols;
        double step = g->item_size + g->gap;
        double x = g->base->x + col * step;
        double y = g->base->y + row * step;
        double w = g->item_size, h = g->item_size;

        lane_color bg;
        if (g->selected && strcmp(it->path, g->selected) == 0)
            bg = g->accent;
        else if (i == g->hover_idx)
            bg = g->bg_focus;
        else
            bg = g->bg_card;
        lane_draw_rounded_rect(d, x, y, w, h, 5, bg);

        if (!it->surface && it->thumb)
            it->surface = lane_draw_load_png(it->thumb);
        if (it->surface) {
            double tw = (double)cairo_image_surface_get_width(it->surface);
            double th = (double)cairo_image_surface_get_height(it->surface);
            if (tw > 0 && th > 0) {
                double scale = (w - 8) / tw < (h - 8) / th
                    ? (w - 8) / tw : (h - 8) / th;
                double dw = tw * scale, dh = th * scale;
                lane_draw_surface(d, it->surface,
                                  x + (w - dw) / 2, y + (h - dh) / 2,
                                  dw, dh);
            }
        }
    }
}
