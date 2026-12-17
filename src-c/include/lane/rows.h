#ifndef LANE_ROWS_H
#define LANE_ROWS_H

#include "lane/widget.h"

typedef struct lane_rows lane_rows;

struct lane_rows {
    lane_widget *base;
    double group_width, name_width, value_width;
    double row_height, row_spacing, col_gap;
    char group_font[64], name_font[64], value_font[64];
    lane_color group_color, name_color, value_color;
    int value_align_right;

    char **ids;
    char **groups;
    char **names;
    char **values;
    char **markups;
    int nrows, cap;
};

lane_rows *lane_rows_new(double group_width, double name_width,
                         double value_width, double row_height);
void lane_rows_free(lane_rows *r);

int lane_rows_add_row(lane_rows *r, const char *id, const char *group,
                      const char *name);
int lane_rows_set(lane_rows *r, const char *id, double value,
                  const char *format);
int lane_rows_set_text(lane_rows *r, const char *id, const char *text);
int lane_rows_set_markup(lane_rows *r, const char *id, const char *markup);
int lane_rows_count(const lane_rows *r);

void lane_rows_draw(lane_rows *r, lane_draw *d,
                    double x, double y, double w, double h);

#endif
