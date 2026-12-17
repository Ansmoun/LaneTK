#include "lane/ewmh.h"
#include "lane/window.h"

#include <stdio.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static int prop_events;
static xcb_atom_t last_atom;
static void prop_cb(xcb_atom_t prop, xcb_window_t win, void *ud)
{
    (void)win;
    (void)ud;
    prop_events++;
    last_atom = prop;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    lane_server *s = lane_server_open(NULL);
    if (!s) {
        printf("test_ewmh: sin display X, saltando\n");
        printf("%d/%d checks OK\n", checks - failures, checks);
        return failures ? 1 : 0;
    }

    lane_ewmh *e = lane_ewmh_new(s);
    CHECK(e != NULL);

    char name[128];
    lane_ewmh_wm_name(e, name, sizeof name);
    CHECK(name[0] == '\0'); /* xvfb sin WM */

    xcb_atom_t sup[64];
    CHECK(lane_ewmh_supported(e, sup, 64) == 0);

    xcb_window_t cl[32];
    CHECK(lane_ewmh_client_list(e, cl, 32) == 0);
    CHECK(lane_ewmh_active_window(e) == 0);
    CHECK(lane_ewmh_current_desktop(e) == -1);
    CHECK(lane_ewmh_desktop_count(e) == -1);

    const char *dnames[8];
    CHECK(lane_ewmh_desktop_names(e, dnames, 8) == 0);

    /* window_name de una ventana propia */
    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_NORMAL;
    wo.x = 10;
    wo.y = 10;
    wo.w = 100;
    wo.h = 80;
    wo.title = "ventana ewmh";
    lane_win *w = lane_win_new(s, &wo);
    CHECK(w != NULL);
    char wname[128];
    CHECK(lane_ewmh_window_name(e, lane_win_id(w), wname, sizeof wname) == 0);
    CHECK(strcmp(wname, "ventana ewmh") == 0);

    /* client messages se envian sin WM: no crashea, devuelve 1 */
    CHECK(lane_ewmh_set_current_desktop(e, 0) == 1);
    CHECK(lane_ewmh_activate_window(e, lane_win_id(w), 0) == 1);
    CHECK(lane_ewmh_close_window(e, lane_win_id(w)) == 1);
    CHECK(lane_ewmh_wm_state(e, lane_win_id(w), 2, sup[0], sup[0]) == 1);
    CHECK(lane_ewmh_window_desktop(e, lane_win_id(w)) == -1);
    CHECK(lane_ewmh_move_window_to_desktop(e, lane_win_id(w), 1) == 1);

    /* subscribe / unsubscribe */
    prop_events = 0;
    int id = lane_ewmh_subscribe(e, prop_cb, NULL);
    CHECK(id > 0);
    lane_ewmh_unsubscribe(e, id);
    lane_ewmh_unsubscribe(e, -5);

    lane_win_close(w, "test ewmh fin");
    lane_ewmh_free(e);
    lane_server_free(s);

    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
