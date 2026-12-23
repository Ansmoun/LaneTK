#ifndef LANE_CONTROLS_H
#define LANE_CONTROLS_H

#include "lane/widget.h"

typedef struct lane_dropdown lane_dropdown;
typedef struct lane_check lane_check;
typedef struct lane_radiogroup lane_radiogroup;

typedef void (*lane_ctrl_change_fn)(void *w, int index, void *ud);

lane_dropdown *lane_dropdown_new(const char *font_desc);
void lane_dropdown_free(lane_dropdown *dd);
void lane_dropdown_add(lane_dropdown *dd, const char *option);
void lane_dropdown_clear(lane_dropdown *dd);
int lane_dropdown_count(const lane_dropdown *dd);
int lane_dropdown_selected(const lane_dropdown *dd);
void lane_dropdown_select(lane_dropdown *dd, int index, int silent);
void lane_dropdown_set_open(lane_dropdown *dd, int open);
int lane_dropdown_open(const lane_dropdown *dd);
void lane_dropdown_set_change_cb(lane_dropdown *dd, lane_ctrl_change_fn cb,
                                 void *ud);
int lane_dropdown_click_item(lane_dropdown *dd, int index);
int lane_dropdown_move(lane_dropdown *dd, int delta);
void lane_dropdown_draw(lane_dropdown *dd, lane_draw *d, double x, double y,
                        double w, double item_h);

lane_check *lane_check_new(const char *label, int checked);
void lane_check_free(lane_check *ck);
int lane_check_checked(const lane_check *ck);
void lane_check_set(lane_check *ck, int v, int silent);
void lane_check_toggle(lane_check *ck);
void lane_check_set_change_cb(lane_check *ck, lane_ctrl_change_fn cb, void *ud);
void lane_check_draw(lane_check *ck, lane_draw *d, double x, double y,
                     double box);

typedef struct {
    lane_color bg_focus;
    lane_color separator;
    lane_color accent;
    lane_color fg;
} lane_radiogroup_theme;

typedef void (*lane_radiogroup_select_fn)(const char *id, void *ud);

lane_radiogroup *lane_radiogroup_new(const char *font_desc);
void lane_radiogroup_free(lane_radiogroup *rg);
void lane_radiogroup_add(lane_radiogroup *rg, const char *label);
void lane_radiogroup_add_item(lane_radiogroup *rg, const char *id,
                              const char *label);
int lane_radiogroup_selected(const lane_radiogroup *rg);
const char *lane_radiogroup_selected_id(const lane_radiogroup *rg);
void lane_radiogroup_set_selected(lane_radiogroup *rg, const char *id);
void lane_radiogroup_select(lane_radiogroup *rg, int index, int silent);
void lane_radiogroup_set_change_cb(lane_radiogroup *rg, lane_ctrl_change_fn cb,
                                   void *ud);
void lane_radiogroup_set_select_cb(lane_radiogroup *rg,
                                   lane_radiogroup_select_fn cb, void *ud);
void lane_radiogroup_set_row_h(lane_radiogroup *rg, double row_h);
void lane_radiogroup_set_theme(lane_radiogroup *rg,
                               const lane_radiogroup_theme *theme);
int lane_radiogroup_count(const lane_radiogroup *rg);
int lane_radiogroup_press(lane_radiogroup *rg, double x, double y, int button);
lane_widget *lane_radiogroup_widget(lane_radiogroup *rg);
void lane_radiogroup_draw(lane_radiogroup *rg, lane_draw *d, double x,
                          double y, double row_h);
void lane_radiogroup_draw_in(lane_radiogroup *rg, lane_draw *d, double x,
                             double y, double w);

#endif
