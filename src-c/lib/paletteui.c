#include "lane/paletteui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *DEFAULT_KEYS[] = { "bg", "bg_card", "accent", "fg",
                                      "urgent" };

lane_palettepreview *lane_palettepreview_new(const char *path,
                                             double swatch_h)
{
    lane_palettepreview *pp = calloc(1, sizeof *pp);
    if (!pp) return NULL;
    pp->base = lane_widget_new(NULL);
    if (!pp->base) { free(pp); return NULL; }
    pp->base->cud = pp;
    pp->path = path ? strdup(path) : NULL;
    pp->swatch_h = swatch_h > 0 ? swatch_h : 20;
    pp->gap = 2;
    pp->corner_radius = 3;
    lane_palettepreview_set_keys(pp, DEFAULT_KEYS, 5);
    pp->base->min_h = pp->base->max_h = pp->swatch_h;
    pp->base->min_w = 40;
    pp->base->max_w = 10000;
    return pp;
}

void lane_palettepreview_free(lane_palettepreview *pp)
{
    if (!pp) return;
    free(pp->path);
    for (int i = 0; i < pp->nkeys; i++) free(pp->keys[i]);
    free(pp->keys);
    if (pp->base) {
        pp->base->destroy = NULL;
        lane_widget_free(pp->base);
    }
    free(pp);
}

void lane_palettepreview_set_palette(lane_palettepreview *pp,
                                     const char *path)
{
    if (!pp) return;
    free(pp->path);
    pp->path = path ? strdup(path) : NULL;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
void lane_palettepreview_set_keys(lane_palettepreview *pp,
                                  const char *const *keys, int n)
{
    if (!pp || !keys || n < 1) return;
    for (int i = 0; i < pp->nkeys; i++) free(pp->keys[i]);
    char **nk = realloc(pp->keys, (size_t)n * sizeof *nk);
    if (!nk) { pp->nkeys = 0; return; }
    pp->keys = nk;
    pp->capkeys = n;
    for (int i = 0; i < n; i++)
        pp->keys[i] = strdup(keys[i] ? keys[i] : "");
    pp->nkeys = n;
}

void lane_palettepreview_draw(lane_palettepreview *pp, lane_draw *d,
                              double x, double y, double w, double h)
{
    if (!pp || !d || !pp->path) return;
    lane_palette *p = lane_palette_load(pp->path);
    if (!p) return;
    int n = pp->nkeys;
    if (n < 1) {
        lane_palette_free(p);
        return;
    }
    double sw = (w - (double)(n - 1) * pp->gap) / n;
    double sy = y + (h - pp->swatch_h) / 2;
    for (int i = 0; i < n; i++) {
        const char *hex = lane_palette_get(p, pp->keys[i]);
        if (!hex) continue;
        lane_color c;
        if (lane_color_parse(&c, hex) != 0) continue;
        lane_draw_rounded_rect(d, x + i * (sw + pp->gap), sy,
                               sw, pp->swatch_h, pp->corner_radius, c);
    }
    lane_palette_free(p);
}

lane_palettepicker *lane_palettepicker_new(const char *dir, double row_h)
{
    lane_palettepicker *pk = calloc(1, sizeof *pk);
    if (!pk) return NULL;
    pk->base = lane_widget_new(NULL);
    if (!pk->base) { free(pk); return NULL; }
    pk->base->cud = pk;
    snprintf(pk->dir, sizeof pk->dir, "%s", dir ? dir : "");
    pk->row_h = row_h > 0 ? row_h : 34;
    pk->swatch_h = 18;
    pk->swatch_w = 26;
    pk->gap = 2;
    pk->corner_radius = 3;
    pk->bg_focus = lane_color_rgba(0.22, 0.24, 0.30, 1.0);
    pk->fg = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    lane_palettepicker_set_keys(pk, DEFAULT_KEYS, 5);
    pk->base->min_w = 140;
    pk->base->max_w = 10000;
    return pk;
}

void lane_palettepicker_free(lane_palettepicker *pk)
{
    if (!pk) return;
    for (int i = 0; i < pk->nnames; i++) free(pk->names[i]);
    free(pk->names);
    for (int i = 0; i < pk->nkeys; i++) free(pk->keys[i]);
    free(pk->keys);
    free(pk->selected);
    if (pk->base) {
        pk->base->destroy = NULL;
        lane_widget_free(pk->base);
    }
    free(pk);
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
void lane_palettepicker_set_names(lane_palettepicker *pk,
                                  const char *const *names, int n)
{
    if (!pk || n < 0) return;
    for (int i = 0; i < pk->nnames; i++) free(pk->names[i]);
    if (n == 0) {
        free(pk->names);
        pk->names = NULL;
        pk->nnames = pk->capnames = 0;
    } else {
        char **nn = realloc(pk->names, (size_t)n * sizeof *nn);
        if (!nn) { pk->nnames = 0; return; }
        pk->names = nn;
        pk->capnames = n;
        for (int i = 0; i < n; i++)
            pk->names[i] = strdup(names[i] ? names[i] : "");
        pk->nnames = n;
    }
    pk->base->min_h = pk->base->max_h = pk->nnames * pk->row_h;
}
#pragma GCC diagnostic pop

void lane_palettepicker_set_selected(lane_palettepicker *pk,
                                     const char *name)
{
    if (!pk) return;
    free(pk->selected);
    pk->selected = name ? strdup(name) : NULL;
}

const char *lane_palettepicker_selected(const lane_palettepicker *pk)
{
    return pk ? pk->selected : NULL;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
void lane_palettepicker_set_keys(lane_palettepicker *pk,
                                 const char *const *keys, int n)
{
    if (!pk || !keys || n < 1) return;
    for (int i = 0; i < pk->nkeys; i++) free(pk->keys[i]);
    char **nk = realloc(pk->keys, (size_t)n * sizeof *nk);
    if (!nk) { pk->nkeys = 0; return; }
    pk->keys = nk;
    pk->capkeys = n;
    for (int i = 0; i < n; i++)
        pk->keys[i] = strdup(keys[i] ? keys[i] : "");
    pk->nkeys = n;
}
#pragma GCC diagnostic pop

void lane_palettepicker_set_colors(lane_palettepicker *pk,
                                   lane_color bg_focus, lane_color fg)
{
    if (!pk) return;
    pk->bg_focus = bg_focus;
    pk->fg = fg;
}

void lane_palettepicker_set_select_cb(lane_palettepicker *pk,
                                      lane_palette_select_fn cb, void *ud)
{
    if (!pk) return;
    pk->on_select = cb;
    pk->ud = ud;
}

int lane_palettepicker_press(lane_palettepicker *pk, double my, int button)
{
    if (!pk || button != 1) return 0;
    int i = (int)(my / pk->row_h);
    if (i < 0 || i >= pk->nnames) return 0;
    lane_palettepicker_set_selected(pk, pk->names[i]);
    if (pk->on_select) pk->on_select(pk->names[i], pk->ud);
    return 1;
}

int lane_palettepicker_count(const lane_palettepicker *pk)
{
    return pk ? pk->nnames : 0;
}

void lane_palettepicker_draw(lane_palettepicker *pk, lane_draw *d,
                             double x, double y, double w)
{
    if (!pk || !d) return;
    int nkeys = pk->nkeys;
    double sw_total = nkeys * pk->swatch_w + (double)(nkeys - 1) * pk->gap;

    for (int i = 0; i < pk->nnames; i++) {
        const char *name = pk->names[i];
        double ry = y + i * pk->row_h;
        int sel = pk->selected && strcmp(name, pk->selected) == 0;
        if (sel)
            lane_draw_rounded_rect(d, x, ry + 1, w, pk->row_h - 2, 6,
                                   pk->bg_focus);

        if (pk->dir[0]) {
            char path[512];
            snprintf(path, sizeof path, "%s/%s.lua", pk->dir, name);
            lane_palette *p = lane_palette_load(path);
            if (p) {
                double sx = x + 4;
                for (int ki = 0; ki < nkeys; ki++) {
                    const char *hex = lane_palette_get(p, pk->keys[ki]);
                    if (hex) {
                        lane_color c;
                        if (lane_color_parse(&c, hex) == 0)
                            lane_draw_rounded_rect(d, sx,
                                ry + (pk->row_h - pk->swatch_h) / 2,
                                pk->swatch_w, pk->swatch_h,
                                pk->corner_radius, c);
                    }
                    sx += pk->swatch_w + pk->gap;
                }
                lane_palette_free(p);
            }
        }

        lane_draw_text(d, x + sw_total + 14, ry + (pk->row_h - 15) / 2,
                       "DejaVu Sans 11", pk->fg, name);
    }
}
