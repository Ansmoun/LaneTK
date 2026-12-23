#ifndef LANE_WINDOW_H
#define LANE_WINDOW_H

#include <cairo/cairo.h>
#include <xcb/xcb.h>
#include "lane/draw.h"
#include "lane/server.h"
#include "lane/widget.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LANE_WIN_NORMAL = 0,
    LANE_WIN_DOCK,
    LANE_WIN_DIALOG,
    LANE_WIN_MENU,
    LANE_WIN_DESKTOP,
    LANE_WIN_CHILD,
    LANE_WIN_TRANSIENT
} lane_win_kind;

#define LANE_WIN_POS_DEFAULT 0
#define LANE_WIN_POS_CENTER (-2)
#define LANE_WIN_SHAPE_BOUNDING 0
#define LANE_WIN_SHAPE_INPUT 2

typedef struct {
    int keycode;
    unsigned mods;
    int pressed;
    uint32_t keysym;
    char text[16];
    char name[64];
} lane_key;

typedef struct lane_win_opts {
    lane_win_kind kind;
    lane_win *parent;
    int x, y, w, h;
    int override_redirect;
    int min_w, min_h, max_w, max_h;
    double aspect;
    int strut_left, strut_right, strut_top, strut_bottom;
    int initial_mask_hidden;
    int disable_q_close;
    uint32_t event_mask;
    const char *title;
    const char *app_name;
    const char *class_name;
    lane_widget *root;
    void (*on_measure)(lane_win *win, int *w, int *h, void *ud);
    void (*on_draw)(lane_win *win, lane_draw *d, void *ud);
    void (*on_key)(lane_win *win, const lane_key *k, void *ud);
    void (*on_mouse)(lane_win *win, double x, double y, int button,
                     int state, void *ud);
    void (*on_mouse_release)(lane_win *win, double x, double y, int button,
                             int state, void *ud);
    void (*on_mouse_move)(lane_win *win, double x, double y, void *ud);
    void (*on_resize)(lane_win *win, int w, int h, void *ud);
    void (*on_close)(lane_win *win, void *ud);
    void (*on_focus)(lane_win *win, int in, void *ud);
    void *ud;
} lane_win_opts;

typedef struct {
    short x, y;
    unsigned short w, h;
} lane_rect;

typedef int (*lane_win_interceptor_fn)(lane_win *win, double x, double y,
                                       int button, void *ud);

lane_win *lane_win_new(lane_server *s, const lane_win_opts *opts);
void lane_win_free(lane_win *w);

xcb_window_t lane_win_id(const lane_win *w);
lane_server *lane_win_server(const lane_win *w);
xcb_connection_t *lane_win_conn(const lane_win *w);
int lane_win_is_destroyed(const lane_win *w);
void lane_win_geometry(const lane_win *w, int *x, int *y, int *ow, int *oh);

void lane_win_set_root(lane_win *w, lane_widget *root);
void lane_win_set_click_interceptor(lane_win *w, lane_win_interceptor_fn fn,
                                    void *ud);
void lane_win_draw(lane_win *w);
void lane_win_add_damage(lane_win *w, double x0, double y0, double x1,
                         double y1);
void lane_win_damage_all(lane_win *w);
void lane_win_move(lane_win *w, int x, int y);
void lane_win_move_by(lane_win *w, int dx, int dy);
void lane_win_set_title(lane_win *w, const char *title);
void lane_win_set_input_focus(lane_win *w);
void lane_win_restore_input_focus(lane_win *w);
void lane_win_restore_parent_focus(lane_win *w);
void lane_win_set_focus_widget(lane_win *w, lane_widget *widget);
void lane_win_clear_focus_widget(lane_win *w);
void lane_win_set_overlay(lane_win *w, cairo_surface_t *surface,
                          double x, double y, double alpha);
void lane_win_clear_overlay(lane_win *w);
void lane_win_set_overlay_alpha(lane_win *w, double alpha);
double lane_win_damage_union_ratio(const lane_win *w);
int lane_win_damage_covers_most(const lane_win *w);
void lane_win_relayout(lane_win *w);
void lane_win_run(lane_win *w);
void lane_win_close(lane_win *w, const char *reason);

void lane_win_dispatch(lane_win *w, int etype, xcb_generic_event_t *ev);
/* pass_input: 0 = input sin tocar, 1 = input vacio (pass-through),
 * 2 = input redondeado igual al bounding. */
void lane_win_shape_rounded(lane_win *w, double radius, int pass_input);
/* Shape crudo por rects (XCB_SHAPE_SK_*: 0 bounding, 2 input).
 * Fail-soft si libxcb-shape no esta disponible (dlopen). */
void lane_win_shape_rectangles(lane_win *w, int kind,
                               const xcb_rectangle_t *rects, int n);
void lane_win_shape_clear(lane_win *w, int kind);
void lane_win_shape_mask(lane_win *w, xcb_pixmap_t pixmap, int x, int y);
void lane_win_shape_combine(lane_win *dst, lane_win *src,
                            int x, int y);
void lane_win_shape_offset(lane_win *w, int x, int y, int kind);
void lane_win_grab_pointer(lane_win *w);
void lane_win_ungrab_pointer(lane_win *w);
int lane_win_query_pointer(lane_win *w, int *x, int *y);
int lane_win_ewmh_wm_present(lane_win *w);

#ifdef __cplusplus
}
#endif

#endif
