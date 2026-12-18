/* test_osd — OSD global de volumen/brillo bajo Xvfb. */

#include "lane/osd.h"
#include "lane/server.h"
#include "lane/window.h"

#include <stdio.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static void stop_timer(lane_server *s, void *ud)
{
    (void)ud;
    lane_server_stop(s);
}

static lane_win *dummy_open(lane_server *s)
{
    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_NORMAL;
    wo.x = 10;
    wo.y = 10;
    wo.w = 60;
    wo.h = 40;
    wo.title = "dummy";
    return lane_win_new(s, &wo);
}

static int hidden_calls = 0;
static void check_hidden_timer(lane_server *s, void *ud)
{
    lane_osd *o = ud;
    hidden_calls++;
    CHECK(!lane_osd_visible(o));
    CHECK(lane_osd_window(o) == NULL);
    lane_server_stop(s);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);
    if (!s) return 1;

    lane_osd_cfg cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.timeout_ms = 300;
    cfg.w = 280;
    cfg.h = 52;
    lane_osd *o = lane_osd_open(s, &cfg);
    CHECK(o != NULL);
    CHECK(!lane_osd_visible(o));
    CHECK(lane_osd_pct(o) == -1);

    /* show: visible, geometría abajo al centro */
    CHECK(lane_osd_show(o, 73, "Brillo") == 0);
    CHECK(lane_osd_visible(o));
    CHECK(lane_osd_pct(o) == 73);
    lane_win *w = lane_osd_window(o);
    CHECK(w != NULL);
    int x = 0, y = 0, ow = 0, oh = 0;
    lane_win_geometry(w, &x, &y, &ow, &oh);
    xcb_screen_t *scr = lane_server_screen(s);
    int sw = (int)scr->width_in_pixels;
    int sh = (int)scr->height_in_pixels;
    CHECK(ow == 280 && oh == 52);
    CHECK(x == (sw - 280) / 2);
    CHECK(y == sh - 52 - 48);

    /* saturación de pct */
    CHECK(lane_osd_show(o, 150, NULL) == 0);
    CHECK(lane_osd_pct(o) == 100);
    CHECK(lane_osd_show(o, -5, NULL) == 0);
    CHECK(lane_osd_pct(o) == 0);

    /* timeout: el OSD se destruye solo tras 300ms (dummy mantiene el loop) */
    lane_win *dummy = dummy_open(s);
    CHECK(dummy != NULL);
    lane_server_add_timer(s, 800, 1, check_hidden_timer, o);
    lane_server_run(s);
    CHECK(hidden_calls == 1);
    lane_win_close(dummy, "test");

    /* re-show tras timeout */
    CHECK(lane_osd_show(o, 40, "Volumen") == 0);
    CHECK(lane_osd_visible(o));

    /* re-show mientras visible: reemplaza sin duplicar */
    lane_osd *o2 = o;
    CHECK(lane_osd_show(o2, 55, NULL) == 0);
    CHECK(lane_osd_visible(o2));
    CHECK(lane_osd_pct(o2) == 55);
    CHECK(lane_osd_window(o2) != NULL);
    lane_win *dummy2 = dummy_open(s);
    lane_server_add_timer(s, 50, 1, stop_timer, NULL);
    lane_server_run(s);
    lane_win_close(dummy2, "test");

    /* free con ventana viva: cierra la ventana */
    lane_osd_free(o);
    o = NULL;

    /* defaults */
    lane_osd *d = lane_osd_open(s, NULL);
    if (d) {
        CHECK(lane_osd_show(d, 50, NULL) == 0);
        lane_osd_free(d);
    }

    lane_server_free(s);
    printf("test_osd: %d checks, %d fallos\n", checks, failures);
    return failures != 0;
}
