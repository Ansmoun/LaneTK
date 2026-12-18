#ifndef LANE_KV_H
#define LANE_KV_H

#include "lane/text.h"

typedef struct lane_kv lane_kv;

struct lane_kv {
    lane_widget *base;
    double key_width, row_height, row_spacing, col_gap;
    lane_color key_color, value_color;
    char key_font[64], value_font[64];
    lane_align value_align;
    double alpha;

    char **ids;
    char **labels;
    char **formats;
    char **values;
    char **markups;
    double *key_w;
    int nrows, cap;
    double min_w, min_h;
};

lane_kv *lane_kv_new(double key_width, double row_height);
void lane_kv_free(lane_kv *kv);

int lane_kv_add_row(lane_kv *kv, const char *id, const char *label,
                    const char *format);
int lane_kv_set(lane_kv *kv, const char *id, double value);
int lane_kv_set_text(lane_kv *kv, const char *id, const char *text);
int lane_kv_set_markup(lane_kv *kv, const char *id, const char *markup);
int lane_kv_count(const lane_kv *kv);

void lane_kv_set_alpha(lane_kv *kv, double alpha);

void lane_kv_draw(lane_kv *kv, lane_draw *d,
                  double x, double y, double w, double h);

#endif
