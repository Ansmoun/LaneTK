#include "lane/card.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

lane_card *lane_card_new(const char *title, lane_widget *content,
                         double padding, double corner_radius)
{
    lane_card *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->base = lane_widget_new(NULL);
    if (!c->base) { free(c); return NULL; }
    c->base->cud = c;
    c->title = title ? strdup(title) : NULL;
    c->content = content;
    c->padding = padding > 0 ? padding : 10;
    c->spacing = 8;
    c->corner_radius = corner_radius > 0 ? corner_radius : 8;
    c->bg = lane_color_rgba(0.14, 0.14, 0.18, 1.0);
    snprintf(c->title_font, sizeof c->title_font, "DejaVu Sans Bold 10");
    c->title_color = lane_color_rgba(0.65, 0.65, 0.65, 1.0);
    return c;
}

void lane_card_free(lane_card *c)
{
    if (!c) return;
    free(c->title);
    if (c->base) {
        c->base->destroy = NULL;
        lane_widget_free(c->base);
    }
    free(c);
}

void lane_card_set_title(lane_card *c, const char *title)
{
    if (!c) return;
    free(c->title);
    c->title = title ? strdup(title) : NULL;
    c->title_is_markup = c->title && strchr(c->title, '<') != NULL;
}

void lane_card_set_border(lane_card *c, const lane_color *color)
{
    if (!c) return;
    if (!color) {
        c->has_border = 0;
        return;
    }
    c->border = *color;
    c->has_border = 1;
}

void lane_card_set_bg(lane_card *c, lane_color color)
{
    if (c) c->bg = color;
}

void lane_card_set_min_size(lane_card *c, double min_w, double min_h)
{
    if (!c) return;
    c->min_width = min_w > 0 ? min_w : 0;
    c->min_height = min_h > 0 ? min_h : 0;
}

void lane_card_measure_title(lane_card *c, lane_draw *d)
{
    if (!c || !d) return;
    if (!c->title) {
        c->title_w = 0;
        c->title_h = 0;
        c->title_block_h = 0;
        return;
    }
    double tw = 0, th = 0;
    lane_draw_text_extent_ex(d, c->title_font, c->title,
                             c->title_is_markup, &tw, &th);
    c->title_w = tw;
    c->title_h = th;
    c->title_block_h = th + c->spacing;
}

void lane_card_layout(lane_card *c, double x, double y, double w, double h)
{
    if (!c) return;
    c->base->x = x;
    c->base->y = y;
    c->base->w = w;
    c->base->h = h;
    if (!c->content) return;
    if (c->content->destroy == NULL && c->base->nchildren == 0)
        lane_widget_add_child(c->base, c->content);
    double px0 = x + c->padding;
    double py0 = y + c->padding + c->title_block_h;
    double px1 = x + w - c->padding;
    double py1 = y + h - c->padding;
    c->content->x = px0;
    c->content->y = py0;
    c->content->w = px1 - px0;
    c->content->h = py1 - py0;
}

void lane_card_draw(lane_card *c, lane_draw *d)
{
    if (!c || !d) return;
    double x = c->base->x, y = c->base->y;
    double w = c->base->w, h = c->base->h;

    lane_draw_rounded_rect(d, x, y, w, h, c->corner_radius, c->bg);
    if (c->has_border)
        lane_draw_rounded_rect_outline(d, x + 0.5, y + 0.5, w - 1, h - 1,
                                       c->corner_radius, c->border, 1);

    if (c->title) {
        lane_card_measure_title(c, d);
        double avail = w - c->padding * 2;
        double tx = x + (w - c->title_w) / 2;
        double ty = y + c->padding;
        cairo_save(d->cr);
        cairo_rectangle(d->cr, x + c->padding, y,
                        avail, c->padding + c->title_h + 2);
        cairo_clip(d->cr);
        lane_draw_text_ex(d, tx, ty, c->title_font, c->title_color,
                          c->title, c->title_is_markup, 0);
        cairo_restore(d->cr);
    }

    if (c->content) {
        double px0 = x + c->padding;
        double py0 = y + c->padding + c->title_block_h;
        double px1 = x + w - c->padding;
        double py1 = y + h - c->padding;
        if (px1 > px0 && py1 > py0) {
            cairo_save(d->cr);
            cairo_rectangle(d->cr, px0, py0, px1 - px0, py1 - py0);
            cairo_clip(d->cr);
            if (c->content->visible && c->content->draw)
                c->content->draw(c->content, d);
            cairo_restore(d->cr);
        }
    }
}
