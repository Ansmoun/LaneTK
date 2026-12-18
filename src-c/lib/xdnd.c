/* xdnd.c: protocolo XDND 5 (brecha B1). Sobre la conexion XCB del
 * server; sin dependencias nuevas. Sin INCR: la carga de drop se lee
 * entera de la propiedad (tope practico de una respuesta). */

#include "lane/xdnd.h"
#include "lane/server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xcb/xproto.h>

#define XDND_VERSION 5
#define XDND_MAX_TYPES 8
#define XDND_MAX_TARGETS 16
#define XDND_DATA_MAX (1 << 20)

/* ── atoms ───────────────────────────────────────────────────────── */

static xcb_atom_t atom(lane_server *s, const char *name)
{
    return lane_server_atom(s, name);
}

/* ── registro de targets ─────────────────────────────────────────── */

typedef struct {
    lane_win *w;
    xcb_atom_t types[XDND_MAX_TYPES];
    char names[XDND_MAX_TYPES][64];
    int ntypes;
    lane_xdnd_drop_fn drop;
    void *ud;
} xdnd_target;

static xdnd_target targets[XDND_MAX_TARGETS];
static int ntargets = 0;

static xdnd_target *find_target(lane_win *w)
{
    for (int i = 0; i < ntargets; i++) {
        if (targets[i].w == w) return &targets[i];
    }
    return NULL;
}

void lane_xdnd_set_target(lane_win *w, const char *const *types,
                          int ntypes, lane_xdnd_drop_fn drop, void *ud)
{
    if (!w || !types || ntypes <= 0) return;
    lane_server *s = lane_win_server(w);
    if (!s) return;

    xdnd_target *t = find_target(w);
    if (!t) {
        if (ntargets >= XDND_MAX_TARGETS) return;
        t = &targets[ntargets++];
        memset(t, 0, sizeof *t);
        t->w = w;
    }
    t->ntypes = ntypes > XDND_MAX_TYPES ? XDND_MAX_TYPES : ntypes;
    t->drop = drop;
    t->ud = ud;
    for (int i = 0; i < t->ntypes; i++) {
        t->types[i] = atom(s, types[i]);
        snprintf(t->names[i], sizeof t->names[0], "%s", types[i]);
    }

    xcb_atom_t aware = atom(s, "XdndAware");
    if (aware != XCB_ATOM_NONE) {
        uint32_t ver = XDND_VERSION;
        xcb_change_property(lane_win_conn(w), XCB_PROP_MODE_REPLACE, lane_win_id(w), aware,
                            XCB_ATOM_ATOM, 32, 1, &ver);
    }
}

void lane_xdnd_clear_target(lane_win *w)
{
    xdnd_target *t = find_target(w);
    if (!t) return;
    *t = targets[ntargets - 1];
    ntargets--;
    xcb_atom_t aware = lane_server_atom(lane_win_server(w), "XdndAware");
    if (aware != XCB_ATOM_NONE)
        xcb_delete_property(lane_win_conn(w), lane_win_id(w), aware);
}

/* ── estado del drag (source) ────────────────────────────────────── */

static struct {
    int active;
    int sent_drop;
    int awaiting_finished;
    lane_win *src;
    xcb_atom_t types[XDND_MAX_TYPES];
    int ntypes;
    char *data;
    size_t len;
    lane_xdnd_done_fn on_done;
    void *ud;
    xcb_window_t target;
    int target_accepts;
    long long last_time;
} drag;

int lane_xdnd_drag_active(void)
{
    return drag.active;
}

void lane_xdnd_drag_cancel(void)
{
    if (!drag.active) return;
    lane_server *s = lane_win_server(drag.src);
    xcb_ungrab_pointer(lane_win_conn(drag.src), XCB_CURRENT_TIME);
    if (drag.target != XCB_NONE && drag.target != lane_win_id(drag.src)) {
        xcb_atom_t leave = atom(s, "XdndLeave");
        xcb_client_message_event_t ev;
        memset(&ev, 0, sizeof ev);
        ev.response_type = XCB_CLIENT_MESSAGE;
        ev.format = 32;
        ev.window = drag.target;
        ev.type = leave;
        ev.data.data32[0] = lane_win_id(drag.src);
        xcb_send_event(lane_win_conn(drag.src), 0, drag.target,
                       XCB_EVENT_MASK_NO_EVENT, (const char *)&ev);
    }
    xcb_set_selection_owner(lane_win_conn(drag.src), XCB_NONE, atom(s, "XdndSelection"),
                            XCB_CURRENT_TIME);
    free(drag.data);
    memset(&drag, 0, sizeof drag);
}

void lane_xdnd_drag_start(lane_win *src, const char *const *types,
                          int ntypes, const char *data, size_t len,
                          lane_xdnd_done_fn on_done, void *ud)
{
    if (!src || !types || ntypes <= 0 || drag.active) return;
    if (len > XDND_DATA_MAX) len = XDND_DATA_MAX;

    memset(&drag, 0, sizeof drag);
    drag.active = 1;
    drag.src = src;
    drag.ntypes = ntypes > XDND_MAX_TYPES ? XDND_MAX_TYPES : ntypes;
    lane_server *s = lane_win_server(src);
    for (int i = 0; i < drag.ntypes; i++)
        drag.types[i] = atom(s, types[i]);
    drag.data = malloc(len + 1);
    if (!drag.data) {
        drag.active = 0;
        return;
    }
    memcpy(drag.data, data, len);
    drag.data[len] = '\0';
    drag.len = len;
    drag.on_done = on_done;
    drag.ud = ud;

    /* grab del puntero: seguimos recibiendo motion/release fuera de
     * la ventana origen mientras el drag dure. */
    xcb_grab_pointer_cookie_t gk = xcb_grab_pointer(
        lane_win_conn(src), 1, lane_win_id(src),
        XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_POINTER_MOTION |
            XCB_EVENT_MASK_BUTTON_PRESS,
        XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC, XCB_NONE, XCB_NONE,
        XCB_CURRENT_TIME);
    xcb_grab_pointer_reply_t *gr =
        xcb_grab_pointer_reply(lane_win_conn(src), gk, NULL);
    if (!gr || gr->status != XCB_GRAB_STATUS_SUCCESS) {
        free(gr);
        free(drag.data);
        memset(&drag, 0, sizeof drag);
        return;
    }
    free(gr);
    xcb_flush(lane_win_conn(src));
}

static void send_client_message(xcb_connection_t *c, xcb_window_t to,
                                xcb_atom_t type, uint32_t l[5])
{
    xcb_client_message_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.response_type = XCB_CLIENT_MESSAGE;
    ev.format = 32;
    ev.window = to;
    ev.type = type;
    memcpy(ev.data.data32, l, sizeof(uint32_t) * 5);
    xcb_send_event(c, 0, to, XCB_EVENT_MASK_NO_EVENT,
                   (const char *)&ev);
}

static int drag_type_index(xcb_atom_t a)
{
    for (int i = 0; i < drag.ntypes; i++) {
        if (drag.types[i] == a) return i;
    }
    return -1;
}

/* Ventana bajo el puntero con XdndAware, o 0. */
static xcb_window_t find_drop_target(lane_server *s, double root_x,
                                     double root_y)
{
    xcb_query_pointer_cookie_t pk = xcb_query_pointer(
        lane_server_conn(s), lane_server_root(s));
    xcb_query_pointer_reply_t *pr =
        xcb_query_pointer_reply(lane_server_conn(s), pk, NULL);
    if (!pr) return XCB_NONE;
    xcb_window_t child = pr->child;
    int16_t px = pr->root_x, py = pr->root_y;
    free(pr);
    (void)root_x;
    (void)root_y;

    if (child == XCB_NONE) return XCB_NONE;
    /* los targets propios tambien se resuelven por el mismo camino */
    xcb_atom_t aware = atom(s, "XdndAware");
    xcb_get_property_cookie_t ck = xcb_get_property(
        lane_server_conn(s), 0, child, aware, XCB_ATOM_ATOM, 0, 1);
    xcb_get_property_reply_t *cr =
        xcb_get_property_reply(lane_server_conn(s), ck, NULL);
    if (!cr) return XCB_NONE;
    uint32_t vlen = xcb_get_property_value_length(cr);
    uint32_t *val = xcb_get_property_value(cr);
    int ok = (cr->type == XCB_ATOM_ATOM && vlen >= 4 && val[0] >= 3);
    free(cr);
    (void)px;
    (void)py;
    return ok ? child : XCB_NONE;
}

static void send_enter(lane_server *s, xcb_window_t to)
{
    xcb_atom_t enter = atom(s, "XdndEnter");
    uint32_t l[5];
    l[0] = lane_win_id(drag.src);
    l[1] = ((uint32_t)XDND_VERSION << 24) |
           (drag.ntypes > 3 ? 1u : 0u);
    l[2] = drag.ntypes > 0 ? drag.types[0] : 0;
    l[3] = drag.ntypes > 1 ? drag.types[1] : 0;
    l[4] = drag.ntypes > 2 ? drag.types[2] : 0;
    send_client_message(lane_server_conn(s), to, enter, l);
}

void lane_xdnd_on_motion(lane_win *w, double root_x, double root_y,
                         long long time_ms)
{
    if (!drag.active || !w || w != drag.src || drag.sent_drop) return;
    lane_server *s = lane_win_server(w);
    drag.last_time = time_ms;

    xcb_window_t under = find_drop_target(s, root_x, root_y);
    if (under != drag.target) {
        if (drag.target != XCB_NONE) {
            uint32_t l[5] = { lane_win_id(drag.src), 0, 0, 0, 0 };
            send_client_message(lane_server_conn(s), drag.target, atom(s, "XdndLeave"), l);
        }
        drag.target = under;
        drag.target_accepts = 0;
        if (under != XCB_NONE)
            send_enter(s, under);
    }
    if (drag.target == XCB_NONE) return;

    xcb_atom_t pos = atom(s, "XdndPosition");
    int32_t xi = (int32_t)root_x, yi = (int32_t)root_y;
    uint32_t l[5];
    l[0] = lane_win_id(drag.src);
    l[1] = 0;
    l[2] = ((uint32_t)(xi & 0xffff) << 16) | (uint32_t)(yi & 0xffff);
    l[3] = XCB_CURRENT_TIME;
    l[4] = atom(s, "XdndActionCopy");
    send_client_message(lane_server_conn(s), drag.target, pos, l);
    xcb_flush(lane_win_conn(w));
}

static void finish_drag(int accepted)
{
    lane_server *s = lane_win_server(drag.src);
    xcb_ungrab_pointer(lane_server_conn(s), XCB_CURRENT_TIME);
    lane_xdnd_done_fn cb = drag.on_done;
    void *ud = drag.ud;
    free(drag.data);
    memset(&drag, 0, sizeof drag);
    if (cb) cb(accepted, ud);
}

void lane_xdnd_on_release(lane_win *w, int button, long long time_ms)
{
    if (!drag.active || !w || w != drag.src || drag.sent_drop) return;
    if (button != 1) {
        lane_xdnd_drag_cancel();
        return;
    }
    drag.last_time = time_ms;
    if (drag.target == XCB_NONE || !drag.target_accepts) {
        finish_drag(0);
        return;
    }
    drag.sent_drop = 1;
    lane_server *s = lane_win_server(w);
    xcb_atom_t sel = atom(s, "XdndSelection");
    xcb_set_selection_owner(lane_win_conn(w), lane_win_id(w), sel, XCB_CURRENT_TIME);
    uint32_t l[5];
    l[0] = lane_win_id(w);
    l[1] = 0;
    l[2] = (uint32_t)drag.last_time;
    l[3] = 0;
    l[4] = 0;
    send_client_message(lane_win_conn(w), drag.target, atom(s, "XdndDrop"), l);
    xcb_flush(lane_win_conn(w));
    drag.awaiting_finished = 1;
}

/* ── target ──────────────────────────────────────────────────────── */

static struct {
    lane_win *w;
    xcb_window_t source;
    xcb_atom_t types[XDND_MAX_TYPES];
    int ntypes;
    xcb_atom_t chosen;
    double x, y;
    int accepting;
} tstate;

void lane_xdnd_on_client_message(lane_win *w, void *evp)
{
    if (!w || !evp) return;
    lane_server *s = lane_win_server(w);
    xcb_client_message_event_t *cev = evp;

    xcb_atom_t enter = atom(s, "XdndEnter");
    xcb_atom_t pos = atom(s, "XdndPosition");
    xcb_atom_t leave = atom(s, "XdndLeave");
    xcb_atom_t drop = atom(s, "XdndDrop");
    xcb_atom_t status = atom(s, "XdndStatus");
    xcb_atom_t finished = atom(s, "XdndFinished");

    /* ── como target ── */
    if (cev->type == enter) {
        memset(&tstate, 0, sizeof tstate);
        tstate.w = w;
        tstate.source = cev->data.data32[0];
        int more = (cev->data.data32[1] >> 1) & 1u;
        int n = 0;
        if (!more) {
            for (int i = 2; i <= 4; i++) {
                if (cev->data.data32[i] != XCB_ATOM_NONE && n < 8)
                    tstate.types[n++] = cev->data.data32[i];
            }
        } else {
            xcb_atom_t typelist = atom(s, "XdndTypeList");
            xcb_get_property_cookie_t ck = xcb_get_property(
                lane_server_conn(s), 0, tstate.source, typelist, XCB_ATOM_ATOM, 0, 64);
            xcb_get_property_reply_t *cr =
                xcb_get_property_reply(lane_server_conn(s), ck, NULL);
            if (cr) {
                xcb_atom_t *vals = xcb_get_property_value(cr);
                int cnt = xcb_get_property_value_length(cr) / 4;
                if (cnt > 8) cnt = 8;
                for (int i = 0; i < cnt; i++)
                    tstate.types[n++] = vals[i];
                free(cr);
            }
        }
        tstate.ntypes = n;
        tstate.chosen = XCB_ATOM_NONE;
        return;
    }
    if (cev->type == pos) {
        xdnd_target *t = find_target(w);
        int accept = 0;
        xcb_atom_t chosen = XCB_ATOM_NONE;
        if (t) {
            for (int i = 0; i < t->ntypes && !accept; i++) {
                for (int j = 0; j < tstate.ntypes; j++) {
                    if (tstate.types[j] == t->types[i] &&
                        t->types[i] != XCB_ATOM_NONE) {
                        accept = 1;
                        chosen = t->types[i];
                        break;
                    }
                }
            }
        }
        tstate.accepting = accept;
        tstate.chosen = chosen;
        int16_t x = (int16_t)(cev->data.data32[2] >> 16);
        int16_t y = (int16_t)(cev->data.data32[2] & 0xffff);
        tstate.x = x;
        tstate.y = y;
        uint32_t l[5];
        l[0] = lane_win_id(w);
        l[1] = accept ? 1u : 0u;
        l[2] = 0;
        l[3] = 0;
        l[4] = atom(s, "XdndActionCopy");
        send_client_message(lane_win_conn(w), tstate.source, status, l);
        xcb_flush(lane_win_conn(w));
        return;
    }
    if (cev->type == leave) {
        memset(&tstate, 0, sizeof tstate);
        return;
    }
    if (cev->type == drop) {
        if (!tstate.w || tstate.w != w || !tstate.accepting ||
            tstate.chosen == XCB_ATOM_NONE)
            return;
        xcb_atom_t sel = atom(s, "XdndSelection");
        xcb_convert_selection(lane_win_conn(w), lane_win_id(w), sel, tstate.chosen, sel,
                              cev->data.data32[2]);
        xcb_flush(lane_win_conn(w));
        return;
    }

    /* ── como source ── */
    if (cev->type == status && drag.active && w == drag.src) {
        drag.target_accepts = (int)(cev->data.data32[1] & 1u);
        return;
    }
    if (cev->type == finished && drag.active && w == drag.src &&
        drag.awaiting_finished) {
        finish_drag(drag.target_accepts);
        return;
    }
}

void lane_xdnd_on_selection_notify(lane_win *w, void *evp)
{
    if (!w || !evp) return;
    lane_server *s = lane_win_server(w);
    xcb_selection_notify_event_t *sev = evp;
    xcb_atom_t sel = atom(s, "XdndSelection");
    if (sev->selection != sel || !tstate.w || tstate.w != w) return;

    if (sev->property == XCB_ATOM_NONE || !tstate.accepting) {
        uint32_t l[5];
        l[0] = lane_win_id(w);
        l[1] = 0;
        l[2] = 0;
        l[3] = 0;
        l[4] = 0;
        send_client_message(lane_win_conn(w), tstate.source, atom(s, "XdndFinished"), l);
        memset(&tstate, 0, sizeof tstate);
        return;
    }

    xcb_get_property_cookie_t ck = xcb_get_property(
        lane_win_conn(w), 0, lane_win_id(w), sev->property, XCB_ATOM_ANY, 0, XDND_DATA_MAX / 4);
    xcb_get_property_reply_t *cr = xcb_get_property_reply(lane_win_conn(w), ck, NULL);
    uint32_t l[5];
    l[0] = lane_win_id(w);
    l[1] = 0;
    l[2] = 0;
    l[3] = 0;
    l[4] = 0;
    if (cr) {
        int len = xcb_get_property_value_length(cr);
        char *val = xcb_get_property_value(cr);
        if (len > 0 && val) {
            xdnd_target *t = find_target(w);
            const char *tname = "?";
            if (t) {
                for (int i = 0; i < t->ntypes; i++) {
                    if (t->types[i] == sev->target) {
                        tname = t->names[i];
                        break;
                    }
                }
            }
            if (t && t->drop)
                t->drop(w, tname, val, (size_t)len, tstate.x, tstate.y,
                        t->ud);
        }
        free(cr);
    }
    send_client_message(lane_win_conn(w), tstate.source, atom(s, "XdndFinished"), l);
    xcb_flush(lane_win_conn(w));
    memset(&tstate, 0, sizeof tstate);
}

void lane_xdnd_on_selection_request(lane_win *w, void *evp)
{
    if (!w || !evp || !drag.active) return;
    lane_server *s = lane_win_server(w);
    xcb_selection_request_event_t *req = evp;
    xcb_atom_t sel = atom(s, "XdndSelection");
    if (req->selection != sel) return;

    xcb_atom_t name = req->target;
    int idx = drag_type_index(name);
    if (idx < 0 && drag.ntypes > 0) {
        /* el target pide un tipo distinto: entregar el primero */
        name = drag.types[0];
        idx = 0;
    }
    if (idx < 0 || !drag.data) {
        xcb_selection_notify_event_t ev;
        memset(&ev, 0, sizeof ev);
        ev.response_type = XCB_SELECTION_NOTIFY;
        ev.requestor = req->requestor;
        ev.selection = sel;
        ev.target = req->target;
        ev.property = XCB_ATOM_NONE;
        ev.time = req->time;
        xcb_send_event(lane_win_conn(w), 0, req->requestor,
                       XCB_EVENT_MASK_NO_EVENT, (const char *)&ev);
        xcb_flush(lane_win_conn(w));
        return;
    }

    if (req->property == XCB_ATOM_NONE)
        name = req->target;
    xcb_change_property(lane_win_conn(w), XCB_PROP_MODE_REPLACE, req->requestor,
                        req->property != XCB_ATOM_NONE ? req->property
                                                       : sel,
                        name, 8, (uint32_t)drag.len, drag.data);
    xcb_selection_notify_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.response_type = XCB_SELECTION_NOTIFY;
    ev.requestor = req->requestor;
    ev.selection = sel;
    ev.target = req->target;
    ev.property = req->property != XCB_ATOM_NONE ? req->property : sel;
    ev.time = req->time;
    xcb_send_event(lane_win_conn(w), 0, req->requestor, XCB_EVENT_MASK_NO_EVENT,
                   (const char *)&ev);
    xcb_flush(lane_win_conn(w));
}
