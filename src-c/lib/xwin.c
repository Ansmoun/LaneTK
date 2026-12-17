#include "lane/xwin.h"

#include <string.h>

int lane_xwin_open(lane_xwin *w, const char *disp)
{
    memset(w, 0, sizeof *w);
    w->c = xcb_connect(disp, NULL);
    if (!w->c || xcb_connection_has_error(w->c)) {
        if (w->c) xcb_disconnect(w->c);
        w->c = NULL;
        return -1;
    }

    xcb_screen_iterator_t it = xcb_setup_roots_iterator(xcb_get_setup(w->c));
    if (it.rem == 0) {
        xcb_disconnect(w->c);
        w->c = NULL;
        return -1;
    }
    w->screen = it.data;

    w->win = xcb_generate_id(w->c);
    uint32_t mask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
    uint32_t vals[2] = {
        w->screen->black_pixel,
        XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_EXPOSURE,
    };
    xcb_create_window(w->c, XCB_COPY_FROM_PARENT, w->win, w->screen->root,
                      0, 0, 320, 200, 2, XCB_WINDOW_CLASS_INPUT_OUTPUT,
                      w->screen->root_visual, mask, vals);
    xcb_map_window(w->c, w->win);
    xcb_flush(w->c);
    return 0;
}

int lane_xwin_fd(lane_xwin *w)
{
    return xcb_get_file_descriptor(w->c);
}

xcb_visualtype_t *lane_xwin_visual(lane_xwin *w)
{
    xcb_depth_iterator_t dit = xcb_screen_allowed_depths_iterator(w->screen);
    for (; dit.rem; xcb_depth_next(&dit)) {
        xcb_visualtype_iterator_t vit = xcb_depth_visuals_iterator(dit.data);
        for (; vit.rem; xcb_visualtype_next(&vit)) {
            if (vit.data->visual_id == w->screen->root_visual) return vit.data;
        }
    }
    return NULL;
}

void lane_xwin_close(lane_xwin *w)
{
    if (w->c) {
        xcb_destroy_window(w->c, w->win);
        xcb_flush(w->c);
        xcb_disconnect(w->c);
        w->c = NULL;
    }
}
