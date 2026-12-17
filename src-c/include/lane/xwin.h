#ifndef LANE_XWIN_H
#define LANE_XWIN_H

#include <xcb/xcb.h>

typedef struct {
    xcb_connection_t *c;
    xcb_screen_t *screen;
    xcb_window_t win;
} lane_xwin;

int lane_xwin_open(lane_xwin *w, const char *disp);
int lane_xwin_fd(lane_xwin *w);
xcb_visualtype_t *lane_xwin_visual(lane_xwin *w);
void lane_xwin_close(lane_xwin *w);

#endif
