#include "lane/text.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static void text_update_size(lane_text *t, double tw, double th)
{
    t->text_w = tw;
    t->text_h = th;
    t->base->min_w = tw;
    t->base->min_h = th;
    t->base->max_w = t->fixed ? tw : 10000;
    t->base->max_h = t->fixed ? th : 10000;
}

static void text_remeasure(lane_text *t)
{
    if (!t || !t->base) return;
    lane_draw d;
    double tw = t->text_w;
    double th = t->text_h;
    if (lane_draw_init_image(&d, 1, 1) == 0) {
        lane_text_measure(t, &d, &tw, &th);
        lane_draw_finish(&d);
    } else {
        text_update_size(t, tw, th);
    }
}

static void text_draw_adapter(lane_widget *w, lane_draw *d)
{
    lane_text *t = w->cud;
    if (t) lane_text_draw(t, d, w->x, w->y, w->w, w->h);
}

static void text_measure_adapter(const lane_widget *w, double minw,
                                 double minh, double maxw, double maxh,
                                 double *out_minw, double *out_minh,
                                 double *out_maxw, double *out_maxh)
{
    const lane_text *t = w->cud;
    if (!t || !t->base) return;
    if (out_minw) *out_minw = minw + t->base->min_w;
    if (out_minh) *out_minh = minh + t->base->min_h;
    if (out_maxw) *out_maxw = maxw + t->base->max_w;
    if (out_maxh) *out_maxh = maxh + t->base->max_h;
}

static void text_changed(lane_text *t)
{
    double old_w = t->text_w;
    double old_h = t->text_h;
    text_remeasure(t);
    lane_widget_damage(t->base);
    if (old_w != t->text_w || old_h != t->text_h) {
        if (t->text_w > t->base->w || t->text_h > t->base->h) {
            lane_widget *target = t->base->parent ? t->base->parent : t->base;
            lane_widget_invalidate_layout(target);
        }
    }
}

lane_text *lane_text_new(const char *font_desc, lane_color color,
                         const char *text)
{
    lane_text *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->base = lane_widget_new(NULL);
    if (!t->base) { free(t); return NULL; }
    t->base->cud = t;
    t->base->draw = text_draw_adapter;
    t->base->measure = text_measure_adapter;
    snprintf(t->font_desc, sizeof t->font_desc, "%s",
             font_desc ? font_desc : "DejaVu Sans 12");
    t->color = color;
    t->align = LANE_ALIGN_LEFT;
    t->valign = LANE_VALIGN_CENTER;
    t->wrap = 0;
    t->fixed = 0;
    t->text = strdup(text ? text : "");
    if (!t->text) {
        lane_widget_free(t->base);
        free(t);
        return NULL;
    }
    text_remeasure(t);
    return t;
}

lane_text *lane_text_new_markup(const char *font_desc, lane_color color,
                                const char *markup)
{
    lane_text *t = lane_text_new(font_desc, color, "");
    if (!t) return NULL;
    t->markup = strdup(markup ? markup : "");
    if (!t->markup) {
        lane_text_free(t);
        return NULL;
    }
    text_remeasure(t);
    return t;
}

lane_text *lane_header_new(const char *font_desc, lane_color color,
                           const char *text)
{
    lane_text *t = lane_text_new(font_desc ? font_desc : "DejaVu Sans 11",
                                 color, text);
    if (!t) return NULL;
    if (color.r == 0.0 && color.g == 0.0 && color.b == 0.0 && color.a == 0.0)
        t->color = lane_color_rgba(0.65, 0.65, 0.70, 1.0);
    t->fixed = 1;
    text_remeasure(t);
    return t;
}

void lane_text_free(lane_text *t)
{
    if (!t) return;
    free(t->text);
    free(t->markup);
    if (t->base) {
        t->base->destroy = NULL;
        lane_widget_free(t->base);
    }
    free(t);
}

static void strip_tags(const char *s, char *out, size_t outsz)
{
    size_t o = 0;
    int in_tag = 0;
    for (size_t i = 0; s && s[i]; i++) {
        if (s[i] == '<') { in_tag = 1; continue; }
        if (s[i] == '>') { in_tag = 0; continue; }
        if (in_tag) continue;
        if (o + 1 < outsz) out[o++] = s[i];
    }
    out[o] = '\0';
}

void lane_text_measure(lane_text *t, lane_draw *d, double *w, double *h)
{
    if (!t || !d) return;
    const char *src = t->markup ? t->markup : t->text;
    double tw = 0, th = 0;
    if (t->markup) {
        size_t len = strlen(t->markup);
        char *plain = malloc(len + 1);
        if (plain) {
            strip_tags(t->markup, plain, len + 1);
            lane_draw_text_extent(d, t->font_desc, plain, &tw, &th);
            free(plain);
        } else {
            lane_draw_text_extent_ex(d, t->font_desc, t->markup, 1, &tw, &th);
        }
    } else {
        lane_draw_text_extent(d, t->font_desc, src, &tw, &th);
    }
    text_update_size(t, tw, th);
    if (w) *w = tw;
    if (h) *h = th;
}

void lane_text_set_text(lane_text *t, const char *text)
{
    if (!t) return;
    char *nt = strdup(text ? text : "");
    if (!nt) return;
    free(t->text);
    free(t->markup);
    t->markup = NULL;
    t->text = nt;
    text_changed(t);
}

void lane_text_set_markup(lane_text *t, const char *markup)
{
    if (!t) return;
    char *nm = NULL;
    if (markup) {
        nm = strdup(markup);
        if (!nm) return;
    }
    free(t->markup);
    t->markup = nm;
    text_changed(t);
}

void lane_text_set_color(lane_text *t, lane_color c)
{
    if (!t) return;
    t->color = c;
    lane_widget_damage(t->base);
}

void lane_text_set_align(lane_text *t, lane_align a)
{
    if (!t) return;
    t->align = a;
    lane_widget_damage(t->base);
}
void lane_text_set_valign(lane_text *t, lane_valign a)
{
    if (!t) return;
    t->valign = a;
    lane_widget_damage(t->base);
}
void lane_text_set_wrap(lane_text *t, int wrap)
{
    if (!t) return;
    t->wrap = !!wrap;
    lane_widget_damage(t->base);
}
const char *lane_text_get_text(const lane_text *t)
{
    return t ? t->text : NULL;
}

void lane_text_draw(lane_text *t, lane_draw *d,
                    double x, double y, double w, double h)
{
    if (!t || !d) return;
    double tw = t->text_w;
    double th = t->text_h;

    double tx = x;
    int wrapped = t->wrap && w < tw;
    if (t->align == LANE_ALIGN_CENTER && !wrapped)
        tx = x + (w - tw) / 2.0;
    else if (t->align == LANE_ALIGN_RIGHT && !wrapped)
        tx = x + w - tw;

    double ty = y;
    if (t->valign == LANE_VALIGN_CENTER && !wrapped)
        ty = y + (h - th) / 2.0;
    else if (t->valign == LANE_VALIGN_BOTTOM && !wrapped)
        ty = y + h - th;

    int overflow = (tw > w || th > h);
    if (overflow && !wrapped) {
        cairo_save(d->cr);
        cairo_rectangle(d->cr, x, y, w, h);
        cairo_clip(d->cr);
        lane_draw_text_ex(d, tx, ty, t->font_desc, t->color,
                          t->markup ? t->markup : t->text,
                          t->markup != NULL, 0);
        cairo_restore(d->cr);
        return;
    }

    lane_draw_text_ex(d, tx, ty, t->font_desc, t->color,
                      t->markup ? t->markup : t->text,
                      t->markup != NULL, wrapped ? w : 0);
}
