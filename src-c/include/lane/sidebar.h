#ifndef LANE_SIDEBAR_H
#define LANE_SIDEBAR_H

#include "lane/widget.h"

typedef struct lane_sidebaritem lane_sidebaritem;

struct lane_sidebaritem {
    lane_widget *base;
    char *id;
    char *label;
    int selected;
    int header;
    double indent;
    double height;
    lane_color accent, bg, bg_focus, fg, muted;
    int hover;
    lane_widget_click_fn on_click;
    void *ud;
};

lane_sidebaritem *lane_sidebaritem_new(const char *id, const char *label,
                                       int header, double indent,
                                       double height);
void lane_sidebaritem_free(lane_sidebaritem *si);

void lane_sidebaritem_set_colors(lane_sidebaritem *si, lane_color accent,
                                 lane_color bg, lane_color bg_focus,
                                 lane_color fg, lane_color muted);
void lane_sidebaritem_set_selected(lane_sidebaritem *si, int v);
void lane_sidebaritem_set_hover(lane_sidebaritem *si, int v);
const char *lane_sidebaritem_id(const lane_sidebaritem *si);
int lane_sidebaritem_press(lane_sidebaritem *si, double x, double y,
                           int button);
void lane_sidebaritem_draw(lane_sidebaritem *si, lane_draw *d,
                           double x, double y, double w);

#endif
