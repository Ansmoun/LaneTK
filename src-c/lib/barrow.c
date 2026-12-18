#include "lane/barrow.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lane/dataviz.h"

lane_barrow *lane_barrow_new(double left_width, double row_height)
{
    lane_barrow *b = calloc(1, sizeof *b);
    if (!b) return NULL;
    b->base = lane_widget_new(NULL);
    b->base->anim_kind = LANE_ANIM_KIND_BARROW;
    b->base->anim_target = b;
    if (!b->base) { free(b); return NULL; }
    b->base->cud = b;
    b->left_width = left_width > 0 ? left_width : 60;
    b->pct_width = 0;
    b->detail_width = 0;
    b->row_height = row_height > 0 ? row_height : 14;
    b->row_spacing = 4;
    b->bar_height = 6;
    b->bar_color = lane_color_rgba(0x8e / 255.0, 0xc0 / 255.0, 0x7c / 255.0, 1.0);
    b->bar_bg = lane_color_rgba(0x3c / 255.0, 0x38 / 255.0, 0x36 / 255.0, 1.0);
    b->warn_color = lane_color_rgba(0xe5 / 255.0, 0xb5 / 255.0, 0x67 / 255.0, 1.0);
    b->crit_color = lane_color_rgba(0xe0 / 255.0, 0x60 / 255.0, 0x60 / 255.0, 1.0);
    b->text_warn = 1;
    snprintf(b->label_font, sizeof b->label_font, "DejaVu Sans 10");
    snprintf(b->pct_font, sizeof b->pct_font, "DejaVu Sans Mono 10");
    snprintf(b->detail_font, sizeof b->detail_font, "DejaVu Sans 10");
    b->label_color = lane_color_rgba(0.75, 0.75, 0.80, 1.0);
    b->pct_color = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    b->detail_color = lane_color_rgba(0.60, 0.60, 0.65, 1.0);
    b->pct_color_base_r = b->pct_color.r;
    b->pct_color_base_g = b->pct_color.g;
    b->pct_color_base_b = b->pct_color.b;
    return b;
}

lane_barrow *lane_barrow_new_motors(double left_width, double row_height)
{
    lane_barrow *b = lane_barrow_new(left_width > 0 ? left_width : 40,
                                     row_height);
    if (b) {
        b->pct_width = 0;
        b->detail_width = 0;
    }
    return b;
}

void lane_barrow_free(lane_barrow *b)
{
    if (!b) return;
    lane_barrow_remove_all(b);
    free(b->rows);
    free(b->details);
    if (b->base) {
        b->base->destroy = NULL;
        lane_widget_free(b->base);
    }
    free(b);
}

static lane_barrow_row *barrow_find(lane_barrow *b, const char *id)
{
    for (int i = 0; i < b->nrows; i++)
        if (strcmp(b->rows[i].id, id) == 0) return &b->rows[i];
    return NULL;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
int lane_barrow_add_row(lane_barrow *b, const char *id, const char *label,
                        const lane_color *color)
{
    if (!b || !id || barrow_find(b, id)) return -1;
    if (b->nrows == b->cap) {
        int ncap = b->cap ? b->cap * 2 : 8;
        lane_barrow_row *nr = realloc(b->rows, (size_t)ncap * sizeof *nr);
        if (!nr) return -1;
        b->rows = nr;
        char **nd = realloc(b->details, (size_t)ncap * sizeof *nd);
        if (!nd) return -1;
        b->details = nd;
        b->cap = ncap;
    }
    lane_barrow_row *r = &b->rows[b->nrows];
    memset(r, 0, sizeof *r);
    r->id = strdup(id);
    r->label = strdup(label ? label : "");
    if (!r->id || !r->label) {
        free(r->id);
        free(r->label);
        return -1;
    }
    if (color) {
        r->color = *color;
        r->has_color = 1;
    }
    snprintf(r->empty_text, sizeof r->empty_text, "--");
    r->reveal = 1.0;
    b->details[b->nrows] = strdup("");
    b->nrows++;
    return 0;
}
#pragma GCC diagnostic pop

void lane_barrow_remove_all(lane_barrow *b)
{
    if (!b) return;
    for (int i = 0; i < b->nrows; i++) {
        free(b->rows[i].id);
        free(b->rows[i].label);
        free(b->details[i]);
    }
    b->nrows = 0;
}

int lane_barrow_count(const lane_barrow *b)
{
    return b ? b->nrows : 0;
}

static lane_color barrow_bar_color_for(lane_barrow *b, lane_barrow_row *r)
{
    if (!r->has_pct) return b->bar_color;
    if (b->has_crit_at && r->pct_value >= b->crit_at) return b->crit_color;
    if (b->has_warn_at && r->pct_value >= b->warn_at) return b->warn_color;
    if (r->has_color) return r->color;
    return b->bar_color;
}

static lane_color barrow_text_color_for(lane_barrow *b, lane_barrow_row *r,
                                        int *hit)
{
    *hit = 0;
    if (!r->has_pct) return b->pct_color;
    if (b->has_crit_at && r->pct_value >= b->crit_at) {
        *hit = 1;
        return b->crit_color;
    }
    if (b->has_warn_at && r->pct_value >= b->warn_at) {
        *hit = 1;
        return b->warn_color;
    }
    return b->pct_color;
}

void lane_barrow_set_thresholds(lane_barrow *b, double warn_at,
                                double crit_at)
{
    if (!b) return;
    b->has_warn_at = 1;
    b->has_crit_at = 1;
    b->warn_at = warn_at;
    b->crit_at = crit_at;
}

void lane_barrow_set(lane_barrow *b, const char *id, double pct,
                     int has_pct, const char *detail)
{
    if (!b) return;
    lane_barrow_row *r = barrow_find(b, id);
    if (!r) return;
    r->pct_value = pct;
    r->has_pct = has_pct;
    int hit = 0;
    lane_color c = barrow_text_color_for(b, r, &hit);
    if (b->text_warn) {
        if (hit) {
            b->pct_color.r = c.r;
            b->pct_color.g = c.g;
            b->pct_color.b = c.b;
        } else {
            b->pct_color.r = b->pct_color_base_r;
            b->pct_color.g = b->pct_color_base_g;
            b->pct_color.b = b->pct_color_base_b;
        }
    }
    if (detail) {
        int idx = (int)(r - b->rows);
        free(b->details[idx]);
        b->details[idx] = strdup(detail);
    }
}

void lane_barrow_set_empty(lane_barrow *b, const char *id, const char *text)
{
    if (!b) return;
    lane_barrow_row *r = barrow_find(b, id);
    if (!r) return;
    r->has_pct = 0;
    snprintf(r->empty_text, sizeof r->empty_text, "%s",
             text && text[0] ? text : "--");
    int idx = (int)(r - b->rows);
    free(b->details[idx]);
    b->details[idx] = strdup("");
}

void lane_barrow_set_reveal(lane_barrow *b, const char *id, double reveal)
{
    if (!b) return;
    lane_barrow_row *r = barrow_find(b, id);
    if (!r) return;
    if (reveal < 0) reveal = 0;
    if (reveal > 1) reveal = 1;
    r->reveal = reveal;
}

void lane_barrow_draw(lane_barrow *b, lane_draw *d,
                      double x, double y, double w, double h)
{
    if (!b || !d) return;
    double cy = y;
    double bar_x0 = x + b->left_width + 4;
    double bar_x1 = x + w - b->pct_width - b->detail_width - 8;
    if (bar_x1 < bar_x0) bar_x1 = bar_x0;

    double label_lh = 12, pct_lh = 12, detail_lh = 12;
    {
        double kw = 0, kh = 0;
        lane_draw_text_extent(d, b->label_font, "Ag", &kw, &kh);
        if (kh > 0) label_lh = kh;
        lane_draw_text_extent(d, b->pct_font, "Ag", &kw, &kh);
        if (kh > 0) pct_lh = kh;
        lane_draw_text_extent(d, b->detail_font, "Ag", &kw, &kh);
        if (kh > 0) detail_lh = kh;
    }

    for (int i = 0; i < b->nrows; i++) {
        lane_barrow_row *r = &b->rows[i];
        double ry0 = cy;
        double ry1 = cy + b->row_height;

        double row_bar_w = bar_x1 - bar_x0;
        if (row_bar_w > 0) {
            double pct = (r->has_pct ? r->pct_value : 0) * r->reveal;
            if (pct < 0) pct = 0;
            if (pct > 1) pct = 1;
            double bar_h = b->bar_height;
            lane_gbar(d, bar_x0, (ry0 + ry1) / 2 - bar_h / 2,
                      row_bar_w, bar_h, pct,
                      barrow_bar_color_for(b, r), b->bar_bg, bar_h / 2);
        }

        lane_draw_text(d, x, ry0 + (b->row_height - label_lh) / 2,
                       b->label_font, b->label_color, r->label);

        if (b->pct_width > 0) {
            char ptext[32];
            if (r->has_pct)
                snprintf(ptext, sizeof ptext, "%d%%",
                         (int)floor(r->pct_value * 100));
            else
                snprintf(ptext, sizeof ptext, "%s", r->empty_text);
            lane_color pc = b->pct_color;
            lane_draw_text(d, x + w - b->pct_width - b->detail_width - 4,
                           ry0 + (b->row_height - pct_lh) / 2,
                           b->pct_font, pc, ptext);
        }

        if (b->detail_width > 0 && b->details[i]) {
            lane_draw_text(d, x + w - b->detail_width,
                           ry0 + (b->row_height - detail_lh) / 2,
                           b->detail_font, b->detail_color, b->details[i]);
        }

        cy = ry1 + b->row_spacing;
    }
    (void)h;
}
