#ifndef LANE_CARD_H
#define LANE_CARD_H

#include "lane/widget.h"

typedef struct lane_card lane_card;

struct lane_card {
    lane_widget *base;
    char *title;
    int title_is_markup;
    lane_widget *content;
    double padding, spacing, corner_radius;
    lane_color bg, border;
    int has_border;
    double min_width, min_height;
    char title_font[64];
    lane_color title_color;
    double title_w, title_h, title_block_h;
};

lane_card *lane_card_new(const char *title, lane_widget *content,
                         double padding, double corner_radius);
void lane_card_free(lane_card *c);

void lane_card_set_title(lane_card *c, const char *title);
void lane_card_set_border(lane_card *c, const lane_color *color);
void lane_card_set_bg(lane_card *c, lane_color color);
void lane_card_set_min_size(lane_card *c, double min_w, double min_h);
void lane_card_measure_title(lane_card *c, lane_draw *d);

void lane_card_layout(lane_card *c, double x, double y, double w, double h);
void lane_card_draw(lane_card *c, lane_draw *d);

#endif
