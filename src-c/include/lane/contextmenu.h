#ifndef LANE_CONTEXTMENU_H
#define LANE_CONTEXTMENU_H

#include "lane/draw.h"
#include "lane/menutree.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lane_contextmenu lane_contextmenu;

struct lane_contextmenu {
    lane_mt_menu *items;
    int hover_idx, pending_action, pending_close;
    double x, y, w, h;
    double item_h, pad_x, pad_y, min_w;
    char font[64];
    lane_color bg, fg, muted, accent, separator;
    lane_draw *d;
    double parent_w, parent_h;
    lane_contextmenu *submenu;
    lane_contextmenu *parent;
    int submenu_idx;
    void (*on_action)(int id, void *ud);
    void *ud;
    void (*on_close)(void *cud);
    void *cud;
    void (*on_click_outside)(double gx, double gy, int button, void *o_ud);
    void *o_ud;
    int is_submenu;
    int open;
};

lane_contextmenu *lane_contextmenu_new(void);
void lane_contextmenu_free(lane_contextmenu *cm);
void lane_contextmenu_set_style(lane_contextmenu *cm, const char *font,
                                double item_h, double pad_x, double pad_y,
                                double min_w);
void lane_contextmenu_set_colors(lane_contextmenu *cm, lane_color bg,
                                 lane_color fg, lane_color muted,
                                 lane_color accent, lane_color separator);
void lane_contextmenu_set_action_cb(lane_contextmenu *cm,
                                    void (*cb)(int id, void *ud), void *ud);
void lane_contextmenu_set_close_cb(lane_contextmenu *cm,
                                   void (*cb)(void *cud), void *cud);
void lane_contextmenu_set_click_outside_cb(lane_contextmenu *cm,
                                           void (*cb)(double gx, double gy,
                                                      int button, void *o_ud),
                                           void *o_ud);
void lane_contextmenu_show(lane_contextmenu *cm, lane_draw *d, double x,
                           double y, lane_mt_menu *items, double parent_w,
                           double parent_h);
void lane_contextmenu_close(lane_contextmenu *cm);
int lane_contextmenu_is_open(const lane_contextmenu *cm);
void lane_contextmenu_geometry(const lane_contextmenu *cm, double *x,
                               double *y, double *w, double *h);
void lane_contextmenu_mouse_move(lane_contextmenu *cm, double gx,
                                 double gy);
void lane_contextmenu_press(lane_contextmenu *cm, double gx, double gy,
                            int button);
void lane_contextmenu_release(lane_contextmenu *cm, double gx, double gy,
                              int button);
int lane_contextmenu_key(lane_contextmenu *cm, const char *keyname);
void lane_contextmenu_draw(lane_contextmenu *cm, lane_draw *d);

#ifdef __cplusplus
}
#endif

#endif
