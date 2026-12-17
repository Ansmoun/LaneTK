#ifndef LANE_BARROW_H
#define LANE_BARROW_H

#include "lane/widget.h"

typedef struct {
    char *id;
    char *label;
    lane_color color;
    int has_color;
    double pct_value;
    int has_pct;
    char empty_text[16];
    double bar_x0, bar_y0, bar_x1, bar_y1;
    double reveal;
} lane_barrow_row;

typedef struct lane_barrow lane_barrow;

struct lane_barrow {
    lane_widget *base;
    lane_barrow_row *rows;
    int nrows, cap;
    double left_width, pct_width, detail_width;
    double row_height, row_spacing, bar_height;
    lane_color bar_color, bar_bg;
    int has_warn_at, has_crit_at;
    double warn_at, crit_at;
    lane_color warn_color, crit_color;
    int text_warn;
    char label_font[64], pct_font[64], detail_font[64];
    lane_color label_color, pct_color, detail_color;
    char **details;
    double pct_color_base_r, pct_color_base_g, pct_color_base_b;
};

lane_barrow *lane_barrow_new(double left_width, double row_height);
lane_barrow *lane_barrow_new_motors(double left_width, double row_height);
void lane_barrow_free(lane_barrow *b);

int lane_barrow_add_row(lane_barrow *b, const char *id, const char *label,
                        const lane_color *color);
void lane_barrow_remove_all(lane_barrow *b);
int lane_barrow_count(const lane_barrow *b);

void lane_barrow_set(lane_barrow *b, const char *id, double pct,
                     int has_pct, const char *detail);
void lane_barrow_set_empty(lane_barrow *b, const char *id, const char *text);
void lane_barrow_set_thresholds(lane_barrow *b, double warn_at,
                                double crit_at);
void lane_barrow_set_reveal(lane_barrow *b, const char *id, double reveal);

void lane_barrow_draw(lane_barrow *b, lane_draw *d,
                      double x, double y, double w, double h);

#endif
