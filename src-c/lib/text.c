#include "lane/text.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

lane_text *lane_text_new(const char *font_desc, lane_color color,
                         const char *text)
{
    lane_text *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->base = lane_widget_new(NULL);
    if (!t->base) { free(t); return NULL; }
    t->base->cud = t;
    snprintf(t->font_desc, sizeof t->font_desc, "%s",
             font_desc ? font_desc : "DejaVu Sans 12");
    t->color = color;
    t->align = LANE_ALIGN_LEFT;
    t->valign = LANE_VALIGN_CENTER;
    t->wrap = 0;
    t->fixed = 0;
    t->text = strdup(text ? text : "");
    return t;
}

lane_text *lane_text_new_markup(const char *font_desc, lane_color color,
                                const char *markup)
{
    lane_text *t = lane_text_new(font_desc, color, "");
    if (!t) return NULL;
    t->markup = strdup(markup ? markup : "");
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
    const char *src = t->markup ? t->markup : t->text;
    double tw = 0, th = 0;
    if (t->markup) {
        char plain[1024];
        strip_tags(t->markup, plain, sizeof plain);
        lane_draw_text_extent(d, t->font_desc, plain, &tw, &th);
    } else {
        lane_draw_text_extent(d, t->font_desc, src, &tw, &th);
    }
    t->text_w = tw;
    t->text_h = th;
    if (w) *w = tw;
    if (h) *h = th;
}

void lane_text_set_text(lane_text *t, const char *text)
{
    if (!t) return;
    free(t->text);
    free(t->markup);
    t->markup = NULL;
    t->text = strdup(text ? text : "");
}

void lane_text_set_markup(lane_text *t, const char *markup)
{
    if (!t) return;
    free(t->markup);
    t->markup = strdup(markup ? markup : "");
}

void lane_text_set_color(lane_text *t, lane_color c)
{
    if (!t) return;
    t->color = c;
}

void lane_text_set_align(lane_text *t, lane_align a) { if (t) t->align = a; }
void lane_text_set_valign(lane_text *t, lane_valign a) { if (t) t->valign = a; }
void lane_text_set_wrap(lane_text *t, int wrap) { if (t) t->wrap = wrap; }
const char *lane_text_get_text(const lane_text *t)
{
    return t ? t->text : NULL;
}

void lane_text_draw(lane_text *t, lane_draw *d,
                    double x, double y, double w, double h)
{
    if (!t || !d) return;
    double tw = 0, th = 0;
    lane_text_measure(t, d, &tw, &th);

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
