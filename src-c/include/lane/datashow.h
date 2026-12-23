#ifndef LANE_DATASHOW_H
#define LANE_DATASHOW_H

#include "lane/widget.h"

typedef struct lane_spark lane_spark;
typedef struct lane_ring lane_ring;
typedef struct lane_bignum lane_bignum;
typedef struct lane_pillbar lane_pillbar;
typedef struct lane_stack lane_stack;
typedef struct lane_table lane_table;

lane_spark *lane_spark_new(int capacity, lane_color stroke, lane_color fill);
void lane_spark_free(lane_spark *sp);
void lane_spark_push(lane_spark *sp, double v);
int lane_spark_count(const lane_spark *sp);
double lane_spark_last(const lane_spark *sp);
double lane_spark_min(const lane_spark *sp);
double lane_spark_max(const lane_spark *sp);
void lane_spark_draw(lane_spark *sp, lane_draw *d, double x, double y,
                     double w, double h);

lane_ring *lane_ring_new(double pct, lane_color color);
void lane_ring_free(lane_ring *r);
void lane_ring_set(lane_ring *r, double pct);
void lane_ring_draw(lane_ring *r, lane_draw *d, double cx, double cy,
                    double radius, double thickness, const char *font_desc);

typedef struct {
    const char *value;
    const char *caption;
    const char *unit;
    int size;
    int caption_size;
    lane_color color;
    lane_color caption_color;
    lane_color unit_color;
} lane_bignum_opts;

lane_bignum *lane_bignum_new(const char *font_desc, lane_color color);
lane_bignum *lane_bignum_new_opts(const lane_bignum_opts *opts);
void lane_bignum_free(lane_bignum *bn);
void lane_bignum_set(lane_bignum *bn, const char *value, const char *unit);
void lane_bignum_set_full(lane_bignum *bn, const char *value,
                          const char *caption, const char *unit);
void lane_bignum_draw(lane_bignum *bn, lane_draw *d, double x, double y);
void lane_bignum_draw_in(lane_bignum *bn, lane_draw *d, double x, double y,
                         double w, double h);
lane_widget *lane_bignum_widget(lane_bignum *bn);

lane_pillbar *lane_pillbar_new(int npills);
void lane_pillbar_free(lane_pillbar *pb);
void lane_pillbar_set(lane_pillbar *pb, int idx, double pct, lane_color c);
void lane_pillbar_draw(lane_pillbar *pb, lane_draw *d, double x, double y,
                       double w, double h, double gap);

lane_stack *lane_stack_new(void);
void lane_stack_free(lane_stack *st);
void lane_stack_push(lane_stack *st, lane_widget *w);
int lane_stack_count(const lane_stack *st);
int lane_stack_visible(const lane_stack *st);
void lane_stack_show(lane_stack *st, int index);
void lane_stack_draw(lane_stack *st, lane_draw *d, double x, double y,
                     double w, double h);

typedef void (*lane_table_free_fn)(void *row);
lane_table *lane_table_new(int ncols, const char *const *headers);
void lane_table_free(lane_table *tb);
void lane_table_add_row(lane_table *tb, char **cells, void *ud);
int lane_table_nrows(const lane_table *tb);
void *lane_table_row_ud(const lane_table *tb, int row);
const char *lane_table_cell(const lane_table *tb, int row, int col);
void lane_table_sort(lane_table *tb, int col, int desc);
void lane_table_draw(lane_table *tb, lane_draw *d, double x, double y,
                     double w, const double *col_w, double row_h,
                     const char *font_desc);

#endif
