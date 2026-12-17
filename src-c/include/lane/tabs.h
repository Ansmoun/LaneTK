#ifndef LANE_TABS_H
#define LANE_TABS_H

#include "lane/widget.h"

typedef struct lane_tabstrip lane_tabstrip;

typedef void (*lane_tab_cb)(lane_tabstrip *ts, int id, void *ud);

lane_tabstrip *lane_tabstrip_new(const char *font_desc);
void lane_tabstrip_free(lane_tabstrip *ts);

void lane_tabstrip_set_tabs(lane_tabstrip *ts, const int *ids,
                            const char *const *names, int n, int active_id);
int lane_tabstrip_count(const lane_tabstrip *ts);
int lane_tabstrip_active(const lane_tabstrip *ts);
void lane_tabstrip_set_active(lane_tabstrip *ts, int id);

void lane_tabstrip_set_bar_h(lane_tabstrip *ts, double bar_h);
void lane_tabstrip_set_pad_x(lane_tabstrip *ts, double pad_x);
void lane_tabstrip_set_gap(lane_tabstrip *ts, double gap);
void lane_tabstrip_set_close_size(lane_tabstrip *ts, double close_size);
void lane_tabstrip_set_plus_w(lane_tabstrip *ts, double plus_w);
void lane_tabstrip_set_max_name_chars(lane_tabstrip *ts, int n);
void lane_tabstrip_set_wheel_step(lane_tabstrip *ts, double px);
void lane_tabstrip_set_colors(lane_tabstrip *ts, lane_color bg,
                              lane_color tab, lane_color tab_active,
                              lane_color fg, lane_color fg_active,
                              lane_color close_hover);

void lane_tabstrip_set_cbs(lane_tabstrip *ts, lane_tab_cb on_select,
                           lane_tab_cb on_close, lane_tab_cb on_new,
                           void *ud);
void lane_tabstrip_set_view_size(lane_tabstrip *ts, double w, double h);

void lane_tabstrip_wheel(lane_tabstrip *ts, int direction);
int lane_tabstrip_press(lane_tabstrip *ts, double local_x, double local_y,
                        int button);
void lane_tabstrip_motion(lane_tabstrip *ts, double local_x, double local_y);
void lane_tabstrip_leave(lane_tabstrip *ts);
double lane_tabstrip_content_width(const lane_tabstrip *ts);
double lane_tabstrip_offset(const lane_tabstrip *ts);
void lane_tabstrip_draw(lane_tabstrip *ts, lane_draw *d, double x, double y,
                        double w, double h);

#endif
