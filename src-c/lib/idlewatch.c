/* lane/idlewatch — inactividad y DPMS (B4).
 *
 * idle: XScreenSaver vía dlopen de libxcb-screensaver si existe; si no,
 * fallback interno con el timestamp del último evento de input que
 * procesa lane_server (para un WM basta: Lane recibe los eventos de
 * todas sus ventanas y del root).
 * DPMS: dlopen de libxcb-dpms; sin ella fail-soft (capable=0, el resto
 * -1), como xshape_anim con libxcb-shape.
 */

#include "lane/idlewatch.h"

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <xcb/xcb.h>
#include <xcb/xproto.h>

/* cookies y replies mínimos (mismo layout que los generados) */
typedef struct {
    unsigned int sequence;
} lane_cookie;

typedef struct {
    uint8_t response_type;
    uint8_t state;
    uint16_t sequence;
    uint32_t length;
    uint32_t til_or_since;
    uint32_t idle;
    uint32_t eventMask;
} lane_saver_info_reply;

typedef struct {
    uint8_t response_type;
    uint8_t capable;
    uint16_t sequence;
    uint32_t length;
} lane_dpms_capable_reply;

typedef lane_cookie (*lane_fn_saver_query_info)(xcb_connection_t *,
                                                xcb_window_t);
typedef lane_saver_info_reply *(*lane_fn_saver_query_info_reply)(
    xcb_connection_t *, lane_cookie, xcb_generic_error_t **);
typedef lane_cookie (*lane_fn_dpms_capable)(xcb_connection_t *);
typedef lane_dpms_capable_reply *(*lane_fn_dpms_capable_reply)(
    xcb_connection_t *, lane_cookie, xcb_generic_error_t **);
typedef lane_cookie (*lane_fn_dpms_void_u16)(xcb_connection_t *, uint16_t);
typedef lane_cookie (*lane_fn_dpms_void)(xcb_connection_t *);

struct lane_idlewatch {
    lane_server *s;
    int timeout_ms;
    int interval_ms;
    lane_idlewatch_cb cb;
    void *ud;
    int timer_id;
    int armed;

    void *ss_lib;   /* libxcb-screensaver, NULL si no está */
    lane_fn_saver_query_info saver_query_info;
    lane_fn_saver_query_info_reply saver_query_info_reply;

    void *dpms_lib; /* libxcb-dpms, NULL si no está */
    lane_fn_dpms_capable dpms_capable;
    lane_fn_dpms_capable_reply dpms_capable_reply;
    lane_fn_dpms_void_u16 dpms_force_level;
    lane_fn_dpms_void dpms_enable;
    lane_fn_dpms_void dpms_disable;
};

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void load_screensaver(lane_idlewatch *iw)
{
    iw->ss_lib = dlopen("libxcb-screensaver.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!iw->ss_lib) return;
    iw->saver_query_info = (lane_fn_saver_query_info)
        dlsym(iw->ss_lib, "xcb_screensaver_query_info");
    iw->saver_query_info_reply = (lane_fn_saver_query_info_reply)
        dlsym(iw->ss_lib, "xcb_screensaver_query_info_reply");
    if (!iw->saver_query_info || !iw->saver_query_info_reply) {
        dlclose(iw->ss_lib);
        iw->ss_lib = NULL;
    }
}

static void load_dpms(lane_idlewatch *iw)
{
    iw->dpms_lib = dlopen("libxcb-dpms.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!iw->dpms_lib) return;
    iw->dpms_capable = (lane_fn_dpms_capable)
        dlsym(iw->dpms_lib, "xcb_dpms_capable");
    iw->dpms_capable_reply = (lane_fn_dpms_capable_reply)
        dlsym(iw->dpms_lib, "xcb_dpms_capable_reply");
    iw->dpms_force_level = (lane_fn_dpms_void_u16)
        dlsym(iw->dpms_lib, "xcb_dpms_force_level");
    iw->dpms_enable = (lane_fn_dpms_void)
        dlsym(iw->dpms_lib, "xcb_dpms_enable");
    iw->dpms_disable = (lane_fn_dpms_void)
        dlsym(iw->dpms_lib, "xcb_dpms_disable");
    if (!iw->dpms_capable || !iw->dpms_capable_reply ||
        !iw->dpms_force_level || !iw->dpms_enable || !iw->dpms_disable) {
        dlclose(iw->dpms_lib);
        iw->dpms_lib = NULL;
    }
}

static int dpms_void_call(lane_idlewatch *iw, lane_cookie ck)
{
    xcb_void_cookie_t vc;
    vc.sequence = ck.sequence;
    xcb_generic_error_t *e = xcb_request_check(lane_server_conn(iw->s), vc);
    free(e);
    return e ? -1 : 0;
}

static void idle_tick(lane_server *s, void *ud)
{
    (void)s;
    lane_idlewatch *iw = (lane_idlewatch *)ud;
    if (!iw || !iw->cb) return;
    int idle = lane_idlewatch_idle_ms(iw);
    if (idle >= 0 && idle >= iw->timeout_ms) {
        if (iw->armed) {
            iw->armed = 0;
            iw->cb(iw, idle, iw->ud);
        }
    } else if (idle >= 0) {
        iw->armed = 1;
    }
}

lane_idlewatch *lane_idlewatch_open(lane_server *s, int timeout_ms,
                                    int interval_ms, lane_idlewatch_cb cb,
                                    void *ud)
{
    if (!s) return NULL;
    lane_idlewatch *iw = calloc(1, sizeof *iw);
    if (!iw) return NULL;
    iw->s = s;
    iw->timeout_ms = timeout_ms > 0 ? timeout_ms : 300000;
    iw->interval_ms = interval_ms > 0 ? interval_ms : 1000;
    iw->cb = cb;
    iw->ud = ud;
    iw->armed = 1;
    load_screensaver(iw);
    load_dpms(iw);
    if (cb) {
        iw->timer_id = lane_server_add_timer(s, iw->interval_ms, 0,
                                             idle_tick, iw);
        if (iw->timer_id < 0) {
            free(iw);
            return NULL;
        }
    }
    return iw;
}

void lane_idlewatch_free(lane_idlewatch *iw)
{
    if (!iw) return;
    if (iw->timer_id >= 0)
        lane_server_del_timer(iw->s, iw->timer_id);
    if (iw->ss_lib) dlclose(iw->ss_lib);
    if (iw->dpms_lib) dlclose(iw->dpms_lib);
    free(iw);
}

int lane_idlewatch_idle_ms(lane_idlewatch *iw)
{
    if (!iw) return -1;
    if (iw->ss_lib) {
        lane_cookie ck = iw->saver_query_info(lane_server_conn(iw->s),
                                              lane_server_root(iw->s));
        xcb_generic_error_t *err = NULL;
        lane_saver_info_reply *r =
            iw->saver_query_info_reply(lane_server_conn(iw->s), ck, &err);
        if (err) {
            free(err);
            return -1;
        }
        if (!r) return -1;
        int idle = (int)r->idle;
        free(r);
        return idle;
    }
    /* fallback interno: ms desde el último evento de input */
    long long idle = now_ms() - lane_server_last_input_ms(iw->s);
    return idle > 0 ? (int)idle : 0;
}

int lane_idlewatch_dpms_capable(lane_idlewatch *iw)
{
    if (!iw || !iw->dpms_lib) return 0;
    lane_cookie ck = iw->dpms_capable(lane_server_conn(iw->s));
    xcb_generic_error_t *err = NULL;
    lane_dpms_capable_reply *r =
        iw->dpms_capable_reply(lane_server_conn(iw->s), ck, &err);
    if (err) {
        free(err);
        return 0;
    }
    if (!r) return 0;
    int capable = r->capable != 0;
    free(r);
    return capable;
}

int lane_idlewatch_dpms_force(lane_idlewatch *iw, int level)
{
    if (!iw || !iw->dpms_lib) return -1;
    if (level < 0) level = 0;
    if (level > 3) level = 3;
    lane_cookie ck = iw->dpms_force_level(lane_server_conn(iw->s),
                                          (uint16_t)level);
    return dpms_void_call(iw, ck);
}

int lane_idlewatch_dpms_enable(lane_idlewatch *iw)
{
    if (!iw || !iw->dpms_lib) return -1;
    lane_cookie ck = iw->dpms_enable(lane_server_conn(iw->s));
    return dpms_void_call(iw, ck);
}

int lane_idlewatch_dpms_disable(lane_idlewatch *iw)
{
    if (!iw || !iw->dpms_lib) return -1;
    lane_cookie ck = iw->dpms_disable(lane_server_conn(iw->s));
    return dpms_void_call(iw, ck);
}
