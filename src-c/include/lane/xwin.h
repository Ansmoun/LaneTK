#ifndef LANE_XWIN_H
#define LANE_XWIN_H

#include <xcb/xcb.h>

typedef struct {
    xcb_connection_t *c;
    xcb_screen_t *screen;
    xcb_window_t win;
    int w, h;
} lane_xwin;

#define LANE_XWIN_EVENT_BASE \
    (XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_EXPOSURE)
#define LANE_XWIN_EVENT_INTERACTIVE \
    (LANE_XWIN_EVENT_BASE | XCB_EVENT_MASK_KEY_PRESS | \
     XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_POINTER_MOTION)

int lane_xwin_open(lane_xwin *w, const char *disp);
int lane_xwin_open_geom(lane_xwin *w, const char *disp,
                        int x, int y, int width, int height,
                        uint32_t event_mask);
int lane_xwin_fd(lane_xwin *w);
xcb_visualtype_t *lane_xwin_visual(lane_xwin *w);
int lane_xwin_resize(lane_xwin *w, int width, int height);
int lane_xwin_set_title(lane_xwin *w, const char *title);
int lane_xwin_set_class(lane_xwin *w, const char *name, const char *cls);
int lane_xwin_set_dock(lane_xwin *w, int strut_h);
int lane_xwin_activate_other(lane_xwin *w, xcb_window_t target);
void lane_xwin_close(lane_xwin *w);

#endif
