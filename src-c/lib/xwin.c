#include "lane/xwin.h"
#include "lane/log.h"

#include <stdlib.h>
#include <string.h>

static int lane_xwin_open_with(lane_xwin *w, const char *disp,
                               int x, int y, int width, int height,
                               uint32_t event_mask)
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
    w->w = width;
    w->h = height;

    w->win = xcb_generate_id(w->c);
    uint32_t mask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
    uint32_t vals[2] = {
        w->screen->black_pixel,
        event_mask,
    };
    xcb_create_window(w->c, XCB_COPY_FROM_PARENT, w->win, w->screen->root,
                      x, y, width, height, 2, XCB_WINDOW_CLASS_INPUT_OUTPUT,
                      w->screen->root_visual, mask, vals);
    xcb_map_window(w->c, w->win);
    xcb_flush(w->c);
    return 0;
}

int lane_xwin_open_geom(lane_xwin *w, const char *disp,
                        int x, int y, int width, int height,
                        uint32_t event_mask)
{
    if (width <= 0 || height <= 0) return -1;
    return lane_xwin_open_with(w, disp, x, y, width, height,
                               event_mask ? event_mask : LANE_XWIN_EVENT_BASE);
}

int lane_xwin_open(lane_xwin *w, const char *disp)
{
    return lane_xwin_open_with(w, disp, 0, 0, 320, 200, LANE_XWIN_EVENT_BASE);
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

int lane_xwin_resize(lane_xwin *w, int width, int height)
{
    if (!w->c || width <= 0 || height <= 0) return -1;
    uint32_t vals[2] = { (uint32_t)width, (uint32_t)height };
    xcb_configure_window(w->c, w->win, XCB_CONFIG_WINDOW_WIDTH |
                                     XCB_CONFIG_WINDOW_HEIGHT, vals);
    w->w = width;
    w->h = height;
    xcb_flush(w->c);
    return 0;
}

int lane_xwin_set_title(lane_xwin *w, const char *title)
{
    if (!w->c || !title) return -1;
    xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->win,
                        XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8,
                        (uint32_t)strlen(title), title);
    xcb_flush(w->c);
    return 0;
}

int lane_xwin_set_class(lane_xwin *w, const char *name, const char *cls)
{
    if (!w->c || !name || !cls) return -1;
    size_t ln = strlen(name), lc = strlen(cls);
    char *both = malloc(ln + lc + 2);
    if (!both) return -1;
    memcpy(both, name, ln);
    both[ln] = '\0';
    memcpy(both + ln + 1, cls, lc + 1);
    xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->win,
                        XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 8,
                        (uint32_t)(ln + lc + 2), both);
    free(both);
    xcb_flush(w->c);
    return 0;
}

static void lane_xwin_atom_async(lane_xwin *w, const char *name,
                                 xcb_atom_t *out)
{
    xcb_intern_atom_cookie_t ck = xcb_intern_atom(w->c, 0,
                                                  (uint16_t)strlen(name), name);
    xcb_generic_error_t *err = NULL;
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(w->c, ck, &err);
    if (r && !err) *out = r->atom;
    else *out = XCB_ATOM_NONE;
    free(r);
    free(err);
}

static void lane_xwin_client_message(lane_xwin *w, xcb_window_t target,
                                     xcb_atom_t type, long l0, long l1)
{
    xcb_client_message_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.response_type = XCB_CLIENT_MESSAGE;
    ev.format = 32;
    ev.window = target;
    ev.type = type;
    ev.data.data32[0] = (uint32_t)l0;
    ev.data.data32[1] = (uint32_t)l1;
    ev.data.data32[2] = (uint32_t)w->win;
    xcb_send_event(w->c, 0, w->screen->root,
                   XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT |
                   XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                   (const char *)&ev);
    xcb_flush(w->c);
}

int lane_xwin_set_dock(lane_xwin *w, int strut_h)
{
    if (!w->c) return -1;
    xcb_atom_t t_type = XCB_ATOM_NONE, t_dock = XCB_ATOM_NONE;
    xcb_atom_t t_strut = XCB_ATOM_NONE, t_strutp = XCB_ATOM_NONE;
    lane_xwin_atom_async(w, "_NET_WM_WINDOW_TYPE", &t_type);
    lane_xwin_atom_async(w, "_NET_WM_WINDOW_TYPE_DOCK", &t_dock);
    lane_xwin_atom_async(w, "_NET_WM_STRUT", &t_strut);
    lane_xwin_atom_async(w, "_NET_WM_STRUT_PARTIAL", &t_strutp);

    if (t_type != XCB_ATOM_NONE && t_dock != XCB_ATOM_NONE)
        xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->win, t_type,
                            XCB_ATOM_ATOM, 32, 1, &t_dock);

    int sh = strut_h > 0 ? strut_h : w->h;
    long strut[4] = { 0, 0, 0, sh };
    long strutp[12] = { 0, 0, 0, sh, 0, 0, 0, 0,
                        0, 0, (long)w->w - 1, 0 };
    if (t_strut != XCB_ATOM_NONE)
        xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->win, t_strut,
                            XCB_ATOM_CARDINAL, 32, 4, strut);
    if (t_strutp != XCB_ATOM_NONE)
        xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->win, t_strutp,
                            XCB_ATOM_CARDINAL, 32, 12, strutp);
    xcb_flush(w->c);
    return 0;
}

int lane_xwin_activate_other(lane_xwin *w, xcb_window_t target)
{
    if (!w->c || target == XCB_NONE) return -1;
    xcb_atom_t t = XCB_ATOM_NONE;
    lane_xwin_atom_async(w, "_NET_ACTIVE_WINDOW", &t);
    if (t == XCB_ATOM_NONE) return -1;
    lane_xwin_client_message(w, target, t, 1, XCB_CURRENT_TIME);
    return 0;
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
