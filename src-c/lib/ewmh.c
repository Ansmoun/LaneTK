#include "lane/ewmh.h"
#include "lane/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EWMH_NATOMS 34

typedef enum {
    A_NET_SUPPORTED = 0,
    A_NET_SUPPORTING_WM_CHECK,
    A_NET_WM_NAME,
    A_NET_CLIENT_LIST,
    A_NET_CLIENT_LIST_STACKING,
    A_NET_ACTIVE_WINDOW,
    A_NET_NUMBER_OF_DESKTOPS,
    A_NET_CURRENT_DESKTOP,
    A_NET_DESKTOP_NAMES,
    A_NET_DESKTOP_GEOMETRY,
    A_NET_DESKTOP_VIEWPORT,
    A_NET_WORKAREA,
    A_NET_WM_DESKTOP,
    A_NET_WM_STATE,
    A_NET_WM_STATE_MAXIMIZED_VERT,
    A_NET_WM_STATE_MAXIMIZED_HORZ,
    A_NET_WM_STATE_HIDDEN,
    A_NET_WM_STATE_FULLSCREEN,
    A_NET_WM_STATE_STICKY,
    A_NET_WM_STATE_ABOVE,
    A_NET_WM_STATE_BELOW,
    A_NET_WM_STATE_DEMANDS_ATTENTION,
    A_NET_WM_PID,
    A_NET_WM_WINDOW_TYPE,
    A_NET_WM_WINDOW_TYPE_NORMAL,
    A_NET_WM_WINDOW_TYPE_DIALOG,
    A_NET_WM_WINDOW_TYPE_DOCK,
    A_NET_WM_WINDOW_TYPE_MENU,
    A_NET_WM_WINDOW_TYPE_UTILITY,
    A_NET_WM_WINDOW_TYPE_SPLASH,
    A_NET_CLOSE_WINDOW,
    A_UTF8_STRING,
    A_STRING,
    A_CARDINAL
} ewmh_atom_idx;

static const char *const ewmh_atom_names[EWMH_NATOMS] = {
    "_NET_SUPPORTED",
    "_NET_SUPPORTING_WM_CHECK",
    "_NET_WM_NAME",
    "_NET_CLIENT_LIST",
    "_NET_CLIENT_LIST_STACKING",
    "_NET_ACTIVE_WINDOW",
    "_NET_NUMBER_OF_DESKTOPS",
    "_NET_CURRENT_DESKTOP",
    "_NET_DESKTOP_NAMES",
    "_NET_DESKTOP_GEOMETRY",
    "_NET_DESKTOP_VIEWPORT",
    "_NET_WORKAREA",
    "_NET_WM_DESKTOP",
    "_NET_WM_STATE",
    "_NET_WM_STATE_MAXIMIZED_VERT",
    "_NET_WM_STATE_MAXIMIZED_HORZ",
    "_NET_WM_STATE_HIDDEN",
    "_NET_WM_STATE_FULLSCREEN",
    "_NET_WM_STATE_STICKY",
    "_NET_WM_STATE_ABOVE",
    "_NET_WM_STATE_BELOW",
    "_NET_WM_STATE_DEMANDS_ATTENTION",
    "_NET_WM_PID",
    "_NET_WM_WINDOW_TYPE",
    "_NET_WM_WINDOW_TYPE_NORMAL",
    "_NET_WM_WINDOW_TYPE_DIALOG",
    "_NET_WM_WINDOW_TYPE_DOCK",
    "_NET_WM_WINDOW_TYPE_MENU",
    "_NET_WM_WINDOW_TYPE_UTILITY",
    "_NET_WM_WINDOW_TYPE_SPLASH",
    "_NET_CLOSE_WINDOW",
    "UTF8_STRING",
    "STRING",
    "CARDINAL",
};

#define EWMH_MAX_SUBS 8

typedef struct {
    lane_ewmh_prop_fn cb;
    void *ud;
    int used;
    int id;
} ewmh_sub;

struct lane_ewmh {
    lane_server *srv;
    xcb_connection_t *c;
    xcb_window_t root;
    xcb_atom_t atoms[EWMH_NATOMS];
    ewmh_sub subs[EWMH_MAX_SUBS];
    int next_sub_id;
    char name_buf[128];
};

static xcb_atom_t ewmh_intern(lane_server *s, const char *name)
{
    xcb_intern_atom_cookie_t ck =
        xcb_intern_atom(lane_server_conn(s), 0, (uint16_t)strlen(name),
                        name);
    xcb_intern_atom_reply_t *r =
        xcb_intern_atom_reply(lane_server_conn(s), ck, NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

lane_ewmh *lane_ewmh_new(lane_server *s)
{
    if (!s) return NULL;
    lane_ewmh *e = calloc(1, sizeof *e);
    if (!e) return NULL;
    e->srv = s;
    e->c = lane_server_conn(s);
    e->root = lane_server_root(s);
    for (int i = 0; i < EWMH_NATOMS; i++)
        e->atoms[i] = ewmh_intern(s, ewmh_atom_names[i]);
    return e;
}

void lane_ewmh_free(lane_ewmh *e)
{
    free(e);
}

static uint8_t *ewmh_get_prop(lane_ewmh *e, xcb_window_t win, xcb_atom_t prop,
                              xcb_atom_t type, unsigned len,
                              unsigned *out_len)
{
    if (!e || prop == XCB_ATOM_NONE) return NULL;
    xcb_get_property_cookie_t ck = xcb_get_property(
        e->c, 0, win, prop, type, 0, len);
    xcb_get_property_reply_t *r = xcb_get_property_reply(e->c, ck, NULL);
    if (!r || r->type == XCB_ATOM_NONE || xcb_get_property_value_length(r) <= 0) {
        free(r);
        return NULL;
    }
    if (out_len) *out_len = (unsigned)xcb_get_property_value_length(r);
    return (uint8_t *)xcb_get_property_value(r);
}

const char *lane_ewmh_wm_name(lane_ewmh *e, char *buf, unsigned buflen)
{
    if (!e || !buf || buflen == 0) return NULL;
    buf[0] = '\0';
    unsigned len = 0;
    uint8_t *d = ewmh_get_prop(e, e->root, e->atoms[A_NET_SUPPORTING_WM_CHECK],
                               XCB_ATOM_WINDOW, 1, &len);
    if (!d || len < 4) return buf;
    xcb_window_t wm_win;
    memcpy(&wm_win, d, sizeof wm_win);
    if (wm_win == 0) return buf;
    uint8_t *nd = ewmh_get_prop(e, wm_win, e->atoms[A_NET_WM_NAME],
                                e->atoms[A_UTF8_STRING], 128, &len);
    if (nd) {
        unsigned n = len < buflen - 1 ? len : buflen - 1;
        memcpy(buf, nd, n);
        buf[n] = '\0';
    }
    return buf;
}

int lane_ewmh_supported(lane_ewmh *e, xcb_atom_t *out, int max)
{
    if (!e || !out || max <= 0) return 0;
    unsigned len = 0;
    uint8_t *d = ewmh_get_prop(e, e->root, e->atoms[A_NET_SUPPORTED],
                               XCB_ATOM_ATOM, (unsigned)max, &len);
    if (!d) return 0;
    int n = (int)(len / 4);
    if (n > max) n = max;
    memcpy(out, d, (size_t)n * 4);
    return n;
}

static int ewmh_windows_prop(lane_ewmh *e, xcb_atom_t prop, xcb_window_t *out,
                             int max)
{
    if (!e || !out || max <= 0) return 0;
    unsigned len = 0;
    uint8_t *d = ewmh_get_prop(e, e->root, prop, XCB_ATOM_WINDOW,
                               (unsigned)max, &len);
    if (!d) return 0;
    int n = (int)(len / 4);
    if (n > max) n = max;
    memcpy(out, d, (size_t)n * 4);
    return n;
}

int lane_ewmh_client_list(lane_ewmh *e, xcb_window_t *out, int max)
{
    return ewmh_windows_prop(e, e->atoms[A_NET_CLIENT_LIST], out, max);
}

int lane_ewmh_client_list_stacking(lane_ewmh *e, xcb_window_t *out, int max)
{
    return ewmh_windows_prop(e, e->atoms[A_NET_CLIENT_LIST_STACKING], out,
                             max);
}

xcb_window_t lane_ewmh_active_window(lane_ewmh *e)
{
    unsigned len = 0;
    uint8_t *d = ewmh_get_prop(e, e->root, e->atoms[A_NET_ACTIVE_WINDOW],
                               XCB_ATOM_WINDOW, 1, &len);
    if (!d || len < 4) return 0;
    xcb_window_t w;
    memcpy(&w, d, sizeof w);
    return w;
}

static long ewmh_cardinal_root(lane_ewmh *e, xcb_atom_t prop)
{
    unsigned len = 0;
    uint8_t *d = ewmh_get_prop(e, e->root, prop, XCB_ATOM_CARDINAL, 1, &len);
    if (!d || len < 4) return -1;
    uint32_t v;
    memcpy(&v, d, sizeof v);
    return (long)v;
}

long lane_ewmh_current_desktop(lane_ewmh *e)
{
    return ewmh_cardinal_root(e, e->atoms[A_NET_CURRENT_DESKTOP]);
}

long lane_ewmh_desktop_count(lane_ewmh *e)
{
    return ewmh_cardinal_root(e, e->atoms[A_NET_NUMBER_OF_DESKTOPS]);
}

int lane_ewmh_desktop_names(lane_ewmh *e, const char **out, int max)
{
    if (!e || !out || max <= 0) return 0;
    unsigned len = 0;
    uint8_t *d = ewmh_get_prop(e, e->root, e->atoms[A_NET_DESKTOP_NAMES],
                               e->atoms[A_UTF8_STRING], 4096, &len);
    if (!d) return 0;
    /* strings \0-separados; usamos el buffer del reply directo (no
     * copiable sin retener el reply: copiamos a un storage interno) */
    static char storage[2048];
    unsigned n = len < sizeof storage - 1 ? len : sizeof storage - 1;
    memcpy(storage, d, n);
    storage[n] = '\0';
    int count = 0;
    char *p = storage;
    while (count < max && p < storage + n) {
        if (*p) {
            out[count++] = p;
            p += strlen(p);
        } else {
            p++;
        }
    }
    return count;
}

int lane_ewmh_window_name(lane_ewmh *e, xcb_window_t wid, char *buf,
                          unsigned buflen)
{
    if (!e || !buf || buflen == 0) return -1;
    buf[0] = '\0';
    unsigned len = 0;
    uint8_t *d = ewmh_get_prop(e, wid, e->atoms[A_NET_WM_NAME],
                               e->atoms[A_UTF8_STRING], 256, &len);
    if (!d)
        d = ewmh_get_prop(e, wid, XCB_ATOM_STRING, XCB_ATOM_STRING, 256,
                          &len);
    if (!d) return -1;
    unsigned n = len < buflen - 1 ? len : buflen - 1;
    memcpy(buf, d, n);
    buf[n] = '\0';
    return 0;
}

static int ewmh_send_root_message(lane_ewmh *e, xcb_window_t dest,
                                  xcb_atom_t type, const uint32_t *data,
                                  int ndata)
{
    if (!e || type == XCB_ATOM_NONE) return 0;
    xcb_client_message_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.response_type = XCB_CLIENT_MESSAGE;
    ev.format = 32;
    ev.window = dest;
    ev.type = type;
    for (int i = 0; i < ndata && i < 5; i++)
        ev.data.data32[i] = data[i];
    xcb_send_event(e->c, 0, e->root,
                   XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT |
                       XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                   (const char *)&ev);
    xcb_flush(e->c);
    return 1;
}

int lane_ewmh_set_current_desktop(lane_ewmh *e, unsigned n)
{
    uint32_t data[2] = { n, 0 };
    return ewmh_send_root_message(e, e->root,
                                  e->atoms[A_NET_CURRENT_DESKTOP], data, 2);
}

int lane_ewmh_activate_window(lane_ewmh *e, xcb_window_t wid, unsigned source)
{
    uint32_t data[3] = { source, 0, 0 };
    return ewmh_send_root_message(e, wid, e->atoms[A_NET_ACTIVE_WINDOW],
                                  data, 3);
}

int lane_ewmh_close_window(lane_ewmh *e, xcb_window_t wid)
{
    uint32_t data[2] = { 0, 0 };
    return ewmh_send_root_message(e, wid, e->atoms[A_NET_CLOSE_WINDOW],
                                  data, 2);
}

long lane_ewmh_window_desktop(lane_ewmh *e, xcb_window_t wid)
{
    unsigned len = 0;
    uint8_t *d = ewmh_get_prop(e, wid, e->atoms[A_NET_WM_DESKTOP],
                               XCB_ATOM_CARDINAL, 1, &len);
    if (!d || len < 4) return -1;
    uint32_t v;
    memcpy(&v, d, sizeof v);
    if (v == 0xFFFFFFFFu) return -1; /* sticky */
    return (long)v;
}

int lane_ewmh_move_window_to_desktop(lane_ewmh *e, xcb_window_t wid,
                                     unsigned n)
{
    if (!e || e->atoms[A_NET_WM_DESKTOP] == XCB_ATOM_NONE) return 0;
    uint32_t v = n;
    xcb_change_property(e->c, XCB_PROP_MODE_REPLACE, wid,
                        e->atoms[A_NET_WM_DESKTOP], e->atoms[A_CARDINAL], 32,
                        1, &v);
    xcb_flush(e->c);
    return 1;
}

int lane_ewmh_wm_state(lane_ewmh *e, xcb_window_t wid, int action,
                       xcb_atom_t state1, xcb_atom_t state2)
{
    uint32_t data[4] = { (uint32_t)action, (uint32_t)state1,
                         (uint32_t)state2, 1 };
    return ewmh_send_root_message(e, wid, e->atoms[A_NET_WM_STATE], data, 4);
}

/* ---- suscripcion ---- */

static void ewmh_root_ev(lane_server *s, int etype, xcb_generic_event_t *ev,
                         void *ud)
{
    lane_ewmh *e = ud;
    (void)s;
    if (etype != XCB_PROPERTY_NOTIFY || !ev) return;
    xcb_property_notify_event_t *pev = (xcb_property_notify_event_t *)ev;
    for (int i = 0; i < EWMH_MAX_SUBS; i++) {
        if (e->subs[i].used && e->subs[i].cb)
            e->subs[i].cb(pev->atom, pev->window, e->subs[i].ud);
    }
}

int lane_ewmh_subscribe(lane_ewmh *e, lane_ewmh_prop_fn cb, void *ud)
{
    if (!e || !cb) return -1;
    int have = 0;
    for (int i = 0; i < EWMH_MAX_SUBS; i++)
        if (e->subs[i].used) have = 1;
    if (!have) {
        uint32_t mask = XCB_EVENT_MASK_PROPERTY_CHANGE |
                        XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY;
        xcb_change_window_attributes(e->c, e->root,
                                     XCB_CW_EVENT_MASK, &mask);
        xcb_flush(e->c);
        lane_server_on_root_event(e->srv, ewmh_root_ev, e);
    }
    for (int i = 0; i < EWMH_MAX_SUBS; i++) {
        if (e->subs[i].used) continue;
        e->subs[i].used = 1;
        e->subs[i].cb = cb;
        e->subs[i].ud = ud;
        e->subs[i].id = ++e->next_sub_id;
        return e->subs[i].id;
    }
    return -1;
}

void lane_ewmh_unsubscribe(lane_ewmh *e, int id)
{
    if (!e || id <= 0) return;
    for (int i = 0; i < EWMH_MAX_SUBS; i++) {
        if (!e->subs[i].used || e->subs[i].id != id) continue;
        e->subs[i].used = 0;
        e->subs[i].cb = NULL;
        e->subs[i].ud = NULL;
        e->subs[i].id = 0;
        return;
    }
}
