/* lane/clipboard (B10) — portapapeles con historial sobre X11.
 *
 * Cada instancia crea una ventana inputOnly propia y usa el hook del
 * server para atender SelectionNotify/Request/Clear. El poll del
 * owner va en un timer del server; al detectar owner nuevo (y que no
 * seamos nosotros) convierte la selección a UTF8_STRING.
 */

#include "lane/clipboard.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <xcb/xcb.h>

#define CLIP_NSEL 2
#define CLIP_HIST 32

struct lane_clip {
    lane_server *srv;
    xcb_window_t win;
    lane_clip_change_fn cb;
    void *ud;

    int interval;
    int timer_id;

    xcb_atom_t sel[CLIP_NSEL];
    int waiting[CLIP_NSEL];

    /* ownership */
    char owned_text[CLIP_NSEL][LANE_CLIP_TEXT_MAX];
    int owned[CLIP_NSEL];

    lane_clip_entry hist[CLIP_HIST];
    int nhist;
};

static long long clip_wall_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static xcb_atom_t clip_prop_atom(lane_clip *c)
{
    return lane_server_atom(c->srv, "LANE_CLIP");
}

static void clip_push(lane_clip *c, int sel, const char *text)
{
    if (c->nhist > 0 && c->hist[0].selection == sel &&
        strcmp(c->hist[0].text, text) == 0)
        return; /* dedupe consecutivo */
    if (c->nhist < CLIP_HIST) {
        memmove(&c->hist[1], &c->hist[0],
                (size_t)c->nhist * sizeof c->hist[0]);
        c->nhist++;
    } else {
        memmove(&c->hist[1], &c->hist[0],
                (size_t)(CLIP_HIST - 1) * sizeof c->hist[0]);
    }
    c->hist[0].selection = sel;
    snprintf(c->hist[0].text, sizeof c->hist[0].text, "%s", text);
    c->hist[0].at_ms = clip_wall_ms();
    if (c->cb) {
        lane_clip_entry e = c->hist[0];
        c->cb(&e, c->ud);
    }
}

static void clip_read_notify(lane_clip *c, xcb_selection_notify_event_t *ev)
{
    int sel = -1;
    if (ev->selection == c->sel[0]) sel = 0;
    else if (ev->selection == c->sel[1]) sel = 1;
    if (sel < 0) return;
    c->waiting[sel] = 0;
    if (ev->property == XCB_NONE) return; /* conversión rechazada */

    xcb_connection_t *cn = lane_server_conn(c->srv);
    xcb_get_property_cookie_t ck = xcb_get_property_unchecked(
        cn, 1, c->win, ev->property, XCB_GET_PROPERTY_TYPE_ANY, 0,
        LANE_CLIP_TEXT_MAX);
    xcb_get_property_reply_t *pr = xcb_get_property_reply(cn, ck, NULL);
    if (pr) {
        int accept = 0;
        if (pr->type == lane_server_atom(c->srv, "UTF8_STRING") ||
            pr->type == XCB_ATOM_STRING)
            accept = 1;
        if (accept && pr->format == 8 && pr->value_len > 0) {
            char buf[LANE_CLIP_TEXT_MAX];
            size_t n = (size_t)pr->value_len;
            if (n >= sizeof buf) n = sizeof buf - 1;
            memcpy(buf, xcb_get_property_value(pr), n);
            buf[n] = '\0';
            clip_push(c, sel, buf);
        }
        free(pr);
    }
    xcb_delete_property(cn, c->win, ev->property);
    xcb_flush(cn);
}

static void clip_send_targets(lane_clip *c,
                              xcb_selection_request_event_t *req)
{
    xcb_connection_t *cn = lane_server_conn(c->srv);
    xcb_atom_t targets[4];
    int n = 0;
    targets[n++] = lane_server_atom(c->srv, "TARGETS");
    targets[n++] = lane_server_atom(c->srv, "UTF8_STRING");
    targets[n++] = XCB_ATOM_STRING;
    targets[n++] = lane_server_atom(c->srv, "TEXT");

    xcb_change_property(cn, XCB_PROP_MODE_REPLACE, req->requestor,
                        req->property, XCB_ATOM_ATOM, 32, (uint32_t)n,
                        targets);
    xcb_selection_notify_event_t nt;
    memset(&nt, 0, sizeof nt);
    nt.response_type = XCB_SELECTION_NOTIFY;
    nt.requestor = req->requestor;
    nt.selection = req->selection;
    nt.target = req->target;
    nt.property = req->property;
    nt.time = req->time;
    xcb_send_event(cn, 0, req->requestor, XCB_EVENT_MASK_NO_EVENT,
                   (const char *)&nt);
    xcb_flush(cn);
    (void)c;
}

static void clip_send_text(lane_clip *c,
                           xcb_selection_request_event_t *req)
{
    xcb_connection_t *cn = lane_server_conn(c->srv);
    int sel = req->selection == c->sel[0] ? 0
              : req->selection == c->sel[1] ? 1 : -1;
    if (sel < 0 || !c->owned[sel]) return;

    xcb_atom_t type = XCB_ATOM_STRING;
    if (req->target == lane_server_atom(c->srv, "UTF8_STRING"))
        type = lane_server_atom(c->srv, "UTF8_STRING");

    xcb_change_property(cn, XCB_PROP_MODE_REPLACE, req->requestor,
                        req->property, type, 8,
                        (uint32_t)strlen(c->owned_text[sel]),
                        c->owned_text[sel]);

    xcb_selection_notify_event_t nt;
    memset(&nt, 0, sizeof nt);
    nt.response_type = XCB_SELECTION_NOTIFY;
    nt.requestor = req->requestor;
    nt.selection = req->selection;
    nt.target = req->target;
    nt.property = req->property;
    nt.time = req->time;
    xcb_send_event(cn, 0, req->requestor, XCB_EVENT_MASK_NO_EVENT,
                   (const char *)&nt);
    xcb_flush(cn);
}

static void clip_hook(lane_server *s, int etype, xcb_generic_event_t *ev,
                      void *ud)
{
    lane_clip *c = ud;
    (void)s;
    switch (etype) {
    case XCB_SELECTION_NOTIFY:
        clip_read_notify(c, (xcb_selection_notify_event_t *)ev);
        break;
    case XCB_SELECTION_REQUEST: {
        xcb_selection_request_event_t *req =
            (xcb_selection_request_event_t *)ev;
        if (req->target == lane_server_atom(c->srv, "TARGETS"))
            clip_send_targets(c, req);
        else
            clip_send_text(c, req);
        break;
    }
    case XCB_SELECTION_CLEAR: {
        xcb_selection_clear_event_t *ce =
            (xcb_selection_clear_event_t *)ev;
        if (ce->selection == c->sel[0]) c->owned[0] = 0;
        if (ce->selection == c->sel[1]) c->owned[1] = 0;
        break;
    }
    default:
        break;
    }
}

static void clip_convert(lane_clip *c, int sel)
{
    xcb_connection_t *cn = lane_server_conn(c->srv);
    xcb_convert_selection(cn, c->win, c->sel[sel],
                          lane_server_atom(c->srv, "UTF8_STRING"),
                          clip_prop_atom(c), XCB_CURRENT_TIME);
    xcb_flush(cn);
    c->waiting[sel] = 1;
}

static void clip_poll_cb(lane_server *s, void *ud)
{
    lane_clip *c = ud;
    (void)s;
    xcb_connection_t *cn = lane_server_conn(c->srv);
    for (int i = 0; i < CLIP_NSEL; i++) {
        if (c->owned[i] || c->waiting[i]) continue;
        xcb_get_selection_owner_cookie_t ck =
            xcb_get_selection_owner_unchecked(cn, c->sel[i]);
        xcb_get_selection_owner_reply_t *r =
            xcb_get_selection_owner_reply(cn, ck, NULL);
        if (!r) continue;
        xcb_window_t owner = r->owner;
        free(r);
        if (owner == XCB_NONE || owner == c->win) continue;
        /* Convertimos en cada poll aunque el owner no cambie: el
         * owner puede haber actualizado el contenido. El dedupe
         * consecutivo de clip_push evita duplicar la entrada. */
        clip_convert(c, i);
    }
}

lane_clip *lane_clip_new(lane_server *s, lane_clip_change_fn cb, void *ud)
{
    if (!s) return NULL;
    lane_clip *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->srv = s;
    c->cb = cb;
    c->ud = ud;
    c->interval = 400;
    c->timer_id = -1;
    c->sel[0] = lane_server_atom(s, "CLIPBOARD");
    c->sel[1] = XCB_ATOM_PRIMARY;

    xcb_connection_t *cn = lane_server_conn(s);
    xcb_screen_t *scr = lane_server_screen(s);
    c->win = xcb_generate_id(cn);
    xcb_create_window(cn, XCB_COPY_FROM_PARENT, c->win, scr->root, -1, -1,
                      1, 1, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
                      scr->root_visual, 0, NULL);

    lane_server_set_event_hook(s, clip_hook, c);
    c->timer_id = lane_server_add_timer(s, c->interval, 0, clip_poll_cb, c);
    return c;
}

void lane_clip_set_interval(lane_clip *c, int ms)
{
    if (!c) return;
    if (ms <= 0) ms = 400;
    c->interval = ms;
    if (c->timer_id > 0) lane_server_del_timer(c->srv, c->timer_id);
    c->timer_id = lane_server_add_timer(c->srv, c->interval, 0,
                                        clip_poll_cb, c);
}

int lane_clip_own(lane_clip *c, int selection, const char *text)
{
    if (!c || selection < 0 || selection >= CLIP_NSEL || !text) return -1;
    xcb_connection_t *cn = lane_server_conn(c->srv);
    snprintf(c->owned_text[selection], sizeof c->owned_text[0], "%s",
             text);
    c->owned[selection] = 1;
    c->waiting[selection] = 0;
    xcb_set_selection_owner(cn, c->win, c->sel[selection],
                            XCB_CURRENT_TIME);
    xcb_flush(cn);
    return 0;
}

int lane_clip_owned_by_us(const lane_clip *c, int selection)
{
    if (!c || selection < 0 || selection >= CLIP_NSEL) return 0;
    return c->owned[selection];
}

void lane_clip_pump(lane_clip *c)
{
    if (!c) return;
    clip_poll_cb(c->srv, c);
    lane_server_pump(c->srv);
}

int lane_clip_history_count(const lane_clip *c)
{
    return c ? c->nhist : 0;
}

int lane_clip_history(const lane_clip *c, lane_clip_entry *out, int max)
{
    if (!c || !out || max <= 0) return 0;
    int n = c->nhist < max ? c->nhist : max;
    memcpy(out, c->hist, (size_t)n * sizeof *out);
    return n;
}

const char *lane_clip_last(const lane_clip *c, int selection)
{
    if (!c) return NULL;
    for (int i = 0; i < c->nhist; i++) {
        if (c->hist[i].selection == selection) return c->hist[i].text;
    }
    return NULL;
}

void lane_clip_free(lane_clip *c)
{
    if (!c) return;
    if (c->timer_id > 0) lane_server_del_timer(c->srv, c->timer_id);
    xcb_connection_t *cn = lane_server_conn(c->srv);
    for (int i = 0; i < CLIP_NSEL; i++) {
        if (c->owned[i])
            xcb_set_selection_owner(cn, XCB_NONE, c->sel[i],
                                    XCB_CURRENT_TIME);
    }
    xcb_destroy_window(cn, c->win);
    xcb_flush(cn);
    free(c);
}
