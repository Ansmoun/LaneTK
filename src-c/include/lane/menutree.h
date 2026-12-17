#ifndef LANE_MENUTREE_H
#define LANE_MENUTREE_H

#include "lane/draw.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lane_mt_menu lane_mt_menu;

typedef struct lane_mt_item {
    char *label;
    int sep;
    int header;
    int bold;
    int enabled;
    int id;
    lane_color color;
    int has_color;
    lane_mt_menu *submenu;
} lane_mt_item;

struct lane_mt_menu {
    lane_mt_item *items;
    int nitems, cap;
};

typedef struct lane_mt_level {
    lane_mt_menu *items;
    double x, y, w, h;
} lane_mt_level;

typedef struct lane_menutree {
    lane_mt_level *levels;
    int nlevels, cap;
    int hover_level, hover_idx;
    double win_x, win_y;
    double win_w, win_h;
    double item_h, pad_x, pad_y, min_w, chevron_w;
    char font[64], font_bold[64];
    lane_color bg, fg, muted, accent, separator;
    lane_draw *d;
    double parent_w, parent_h;
    void (*on_action)(int id, void *ud);
    void *ud;
    void (*on_close)(void *cud);
    void *cud;
    int open;
} lane_menutree;

lane_mt_menu *lane_mt_menu_new(void);
void lane_mt_menu_free(lane_mt_menu *mm);
lane_mt_item *lane_mt_add(lane_mt_menu *mm, const char *label, int id);
lane_mt_item *lane_mt_add_sep(lane_mt_menu *mm);
void lane_mt_item_set_bold(lane_mt_item *it, int bold);
void lane_mt_item_set_header(lane_mt_item *it, int header);
void lane_mt_item_set_enabled(lane_mt_item *it, int enabled);
void lane_mt_item_set_color(lane_mt_item *it, lane_color c);
lane_mt_menu *lane_mt_item_submenu(lane_mt_item *it);

lane_menutree *lane_menutree_new(void);
void lane_menutree_free(lane_menutree *mt);
void lane_menutree_set_colors(lane_menutree *mt, lane_color bg,
                              lane_color fg, lane_color muted,
                              lane_color accent, lane_color separator);
void lane_menutree_set_action_cb(lane_menutree *mt,
                                 void (*cb)(int id, void *ud), void *ud);
void lane_menutree_set_close_cb(lane_menutree *mt,
                                void (*cb)(void *cud), void *cud);
void lane_menutree_show(lane_menutree *mt, lane_draw *d, double x,
                        double y, lane_mt_menu *root, double parent_w,
                        double parent_h);
void lane_menutree_close(lane_menutree *mt);
int lane_menutree_is_open(const lane_menutree *mt);
void lane_menutree_geometry(const lane_menutree *mt, double *x, double *y,
                            double *w, double *h);
void lane_menutree_mouse_move(lane_menutree *mt, double mx, double my);
int lane_menutree_press(lane_menutree *mt, double mx, double my,
                        int button);
int lane_menutree_key(lane_menutree *mt, const char *keyname);
void lane_menutree_draw(lane_menutree *mt, lane_draw *d);

#ifdef __cplusplus
}
#endif

#endif
