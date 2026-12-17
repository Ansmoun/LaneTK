#include "lane/log.h"
#include "lane/loop.h"
#include "lane/xwin.h"

#include <stdio.h>
#include <stdlib.h>
#include <xcb/xcb.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

struct xctx {
    int mapped;
    int exposed;
    lane_loop *l;
};

static void on_x(lane_loop *l, int fd, void *ud)
{
    (void)fd;
    struct xctx *c = ud;
    xcb_connection_t *conn = (xcb_connection_t *)c->l;
    xcb_generic_event_t *ev;
    while ((ev = xcb_poll_for_event(conn)) != NULL) {
        int type = ev->response_type & 0x7f;
        if (type == XCB_MAP_NOTIFY) c->mapped++;
        if (type == XCB_EXPOSE) c->exposed++;
        free(ev);
    }
    (void)l;
}

static void quit_cb(lane_loop *l, void *ud)
{
    (void)ud;
    lane_loop_quit(l);
}

int main(void)
{
    lane_xwin w;
    if (lane_xwin_open(&w, NULL) != 0) {
        printf("test_xwin: SKIP (sin servidor X)\n");
        return 0;
    }
    CHECK(w.c != NULL);
    CHECK(w.win != 0);
    CHECK(w.screen != NULL);
    CHECK(lane_xwin_fd(&w) >= 0);

    lane_loop *l = lane_loop_new();
    CHECK(l != NULL);

    struct xctx ctx = { .mapped = 0, .exposed = 0, .l = NULL };
    ctx.l = (lane_loop *)w.c;
    CHECK(lane_loop_add_fd(l, lane_xwin_fd(&w), 0x001, on_x, &ctx) == 0);

    int quit_id = lane_loop_add_timer(l, 500, 0, quit_cb, NULL);
    CHECK(quit_id > 0);
    lane_loop_run(l);
    lane_loop_del_timer(l, quit_id);

    CHECK(xcb_connection_has_error(w.c) == 0);
    CHECK(ctx.mapped >= 1);

    lane_loop_free(l);
    lane_xwin_close(&w);

    lane_xwin bad;
    CHECK(lane_xwin_open(&bad, ":9330") != 0);

    if (n_fail) {
        fprintf(stderr, "test_xwin: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_xwin: TODO OK\n");
    return 0;
}
