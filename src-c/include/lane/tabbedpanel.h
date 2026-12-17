#ifndef LANE_TABBEDPANEL_H
#define LANE_TABBEDPANEL_H

#include "lane/tabsbar.h"
#include "lane/widget.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef lane_widget *(*lane_tabpage_factory)(const char *id, void *ud);
typedef void (*lane_tabpage_start)(const char *id, lane_widget *page,
                                   void *ud);
typedef void (*lane_tabpage_stop)(const char *id, lane_widget *page,
                                  void *ud);

typedef struct lane_tabpage lane_tabpage;

typedef struct lane_tabbedpanel {
    lane_widget *base;
    lane_tabsbar *tabs;
    lane_tabpage **pages;
    int npages;
    int cap;
    lane_tabpage_factory factory;
    lane_tabpage_start start_cb;
    lane_tabpage_stop stop_cb;
    void *ud;
} lane_tabbedpanel;

struct lane_tabpage {
    char *id;
    lane_widget *widget;
    int started;
    int visible;
};

lane_tabbedpanel *lane_tabbedpanel_new(int compact_tabs);
void lane_tabbedpanel_free(lane_tabbedpanel *tp);
void lane_tabbedpanel_set_factory(lane_tabbedpanel *tp,
                                  lane_tabpage_factory factory, void *ud);
void lane_tabbedpanel_set_lifecycle(lane_tabbedpanel *tp,
                                    lane_tabpage_start start_cb,
                                    lane_tabpage_stop stop_cb, void *ud);
int lane_tabbedpanel_add(lane_tabbedpanel *tp, const char *id,
                         const char *label, const char *icon_name,
                         lane_draw *d);
int lane_tabbedpanel_count(const lane_tabbedpanel *tp);
void lane_tabbedpanel_select(lane_tabbedpanel *tp, const char *id);
const char *lane_tabbedpanel_active(const lane_tabbedpanel *tp);
lane_widget *lane_tabbedpanel_page(lane_tabbedpanel *tp, const char *id);
void lane_tabbedpanel_layout(lane_tabbedpanel *tp, double x, double y,
                             double w, double h);
void lane_tabbedpanel_draw(lane_tabbedpanel *tp, lane_draw *d);
int lane_tabbedpanel_press(lane_tabbedpanel *tp, double x, double y,
                           int button);
void lane_tabbedpanel_hover(lane_tabbedpanel *tp, double x, double y);
void lane_tabbedpanel_leave(lane_tabbedpanel *tp);

#ifdef __cplusplus
}
#endif

#endif
