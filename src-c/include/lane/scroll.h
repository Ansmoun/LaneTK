#ifndef LANE_SCROLL_H
#define LANE_SCROLL_H

#include "lane/widget.h"

typedef struct lane_scrollview lane_scrollview;
typedef struct lane_scrollbar lane_scrollbar;

typedef void (*lane_scroll_draw_row_fn)(lane_draw *d, void *item, int idx,
                                        double y, double row_h, double width,
                                        int hover, lane_scrollview *v,
                                        double scroll_x);
typedef void (*lane_scroll_click_fn)(lane_scrollview *v, void *item, int idx,
                                     void *ud);
typedef void (*lane_scroll_change_fn)(lane_scrollview *v, double offset,
                                      double offset_max, double offset_x,
                                      double offset_x_max, void *ud);

struct lane_scrollview {
    lane_widget *base;

    double row_height;
    lane_scroll_draw_row_fn draw_row;
    lane_scroll_click_fn on_click;
    lane_scroll_click_fn on_right_click;
    lane_scroll_click_fn on_blank_click;
    void *click_ud;
    lane_color bg;
    int has_bg;

    void **items;
    int nitems, capitems;

    double offset, offset_max;
    double offset_x, offset_x_max;
    double content_w;
    int hover_idx;

    lane_widget *content;
    double content_h;

    lane_scroll_change_fn on_change;
    void *change_ud;
};

lane_scrollview *lane_scrollview_new(double row_height, lane_scroll_draw_row_fn draw_row);
lane_scrollview *lane_scrollview_new_content(lane_widget *content, double content_h);
void lane_scrollview_free(lane_scrollview *v);

void lane_scrollview_set_items(lane_scrollview *v, void **items, int n);
int lane_scrollview_count(const lane_scrollview *v);
void *lane_scrollview_item_at(const lane_scrollview *v, int idx);

void lane_scrollview_set_content_height(lane_scrollview *v, double h);
void lane_scrollview_set_offset(lane_scrollview *v, double px, int silent);
double lane_scrollview_offset(const lane_scrollview *v);
double lane_scrollview_offset_max(const lane_scrollview *v);
void lane_scrollview_set_offset_x(lane_scrollview *v, double px, int silent);
double lane_scrollview_offset_x(const lane_scrollview *v);
void lane_scrollview_set_content_width(lane_scrollview *v, double w);
void lane_scrollview_set_view_size(lane_scrollview *v, double w, double h);
void lane_scrollview_set_bg(lane_scrollview *v, lane_color c);
void lane_scrollview_set_change_cb(lane_scrollview *v,
                                   lane_scroll_change_fn cb, void *ud);

int lane_scrollview_index_at(const lane_scrollview *v, double local_y);
void lane_scrollview_wheel(lane_scrollview *v, int direction);
void lane_scrollview_press(lane_scrollview *v, double local_x, double local_y,
                           int button);
void lane_scrollview_draw(lane_scrollview *v, lane_draw *d, double x, double y,
                          double w, double h);

struct lane_scrollbar {
    lane_widget *base;

    int vertical;
    double thickness, handle_r, step;
    lane_color color_track, color_handle;
    int auto_hide;
    int visible;

    double length;
    double offset, offset_max;
    int dragging;
    double drag_base, drag_mouse;

    void (*on_change)(lane_scrollbar *b, double offset, void *ud);
    void *ud;
};

lane_scrollbar *lane_scrollbar_new(int vertical, double thickness);
void lane_scrollbar_free(lane_scrollbar *b);
void lane_scrollbar_set_offset(lane_scrollbar *b, double px, int silent);
void lane_scrollbar_set_offset_max(lane_scrollbar *b, double px);
void lane_scrollbar_set_step(lane_scrollbar *b, double px);
double lane_scrollbar_offset_get(const lane_scrollbar *b);
double lane_scrollbar_offset_max_get(const lane_scrollbar *b);
int lane_scrollbar_is_visible(const lane_scrollbar *b);
void lane_scrollbar_set_auto_hide(lane_scrollbar *b, int v);
void lane_scrollbar_set_colors(lane_scrollbar *b, lane_color track,
                               lane_color handle);
void lane_scrollbar_set_change_cb(lane_scrollbar *b,
                                  void (*cb)(lane_scrollbar *, double, void *),
                                  void *ud);
void lane_scrollbar_wheel(lane_scrollbar *b, int direction);
int lane_scrollbar_press(lane_scrollbar *b, double local_x, double local_y,
                         int button);
void lane_scrollbar_motion(lane_scrollbar *b, double local_x, double local_y);
void lane_scrollbar_release(lane_scrollbar *b);
void lane_scrollbar_draw(lane_scrollbar *b, lane_draw *d, double x, double y,
                         double w, double h);

void lane_scrolllink_bind(lane_scrollview *v, lane_scrollbar *b);

#endif
