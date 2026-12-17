#ifndef LANE_TEXT_H
#define LANE_TEXT_H

#include "lane/widget.h"

typedef enum {
    LANE_ALIGN_LEFT = 0,
    LANE_ALIGN_CENTER,
    LANE_ALIGN_RIGHT
} lane_align;

typedef enum {
    LANE_VALIGN_TOP = 0,
    LANE_VALIGN_CENTER,
    LANE_VALIGN_BOTTOM
} lane_valign;

typedef struct lane_text lane_text;

struct lane_text {
    lane_widget *base;
    char *text;
    char *markup;
    char font_desc[64];
    lane_color color;
    lane_align align;
    lane_valign valign;
    int wrap;
    int fixed;
    double text_w, text_h;
};

lane_text *lane_text_new(const char *font_desc, lane_color color,
                         const char *text);
lane_text *lane_text_new_markup(const char *font_desc, lane_color color,
                                const char *markup);
lane_text *lane_header_new(const char *font_desc, lane_color color,
                           const char *text);
void lane_text_free(lane_text *t);

void lane_text_set_text(lane_text *t, const char *text);
void lane_text_set_markup(lane_text *t, const char *markup);
void lane_text_set_color(lane_text *t, lane_color c);
void lane_text_set_align(lane_text *t, lane_align a);
void lane_text_set_valign(lane_text *t, lane_valign a);
void lane_text_set_wrap(lane_text *t, int wrap);
const char *lane_text_get_text(const lane_text *t);
void lane_text_measure(lane_text *t, lane_draw *d, double *w, double *h);

void lane_text_draw(lane_text *t, lane_draw *d,
                    double x, double y, double w, double h);

#endif
