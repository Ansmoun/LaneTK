#ifndef LANE_POPUP_H
#define LANE_POPUP_H

#include "lane/draw.h"

typedef struct {
    char *label;
    char *accel;
    int enabled;
    int id;
} lane_menu_item;

typedef struct {
    lane_menu_item *items;
    int nitems, cap;
    int selected;
    char font_desc[64];
    lane_color bg, fg, sel_bg, sel_fg, border;
} lane_menu;

void lane_menu_init(lane_menu *m, const char *font_desc);
void lane_menu_free(lane_menu *m);
int lane_menu_add(lane_menu *m, const char *label, const char *accel,
                  int id, int enabled);
void lane_menu_clear(lane_menu *m);
int lane_menu_count(const lane_menu *m);
int lane_menu_selected_id(const lane_menu *m);
void lane_menu_move(lane_menu *m, int delta);
void lane_menu_select_at(lane_menu *m, int index);

void lane_menu_layout(const lane_menu *m, lane_draw *d,
                      double item_h, double *out_w, double *out_h);
void lane_menu_draw(lane_menu *m, lane_draw *d,
                    double x, double y, double w, double item_h);
int lane_menu_item_at(const lane_menu *m, double rel_y, double item_h);

void lane_tooltip_draw(lane_draw *d, const char *font_desc,
                       double x, double y, const char *text,
                       lane_color bg, lane_color fg, lane_color border);

#endif
