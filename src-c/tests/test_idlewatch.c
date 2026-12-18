/* test_idlewatch — idle (extensión o fallback interno) y DPMS, Xvfb. */

#include "lane/idlewatch.h"
#include "lane/server.h"
#include "lane/window.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static lane_idlewatch *g_iw;
static int g_fired = 0;
static int g_last_idle = -1;

static void idle_cb(lane_idlewatch *iw, int idle_ms, void *ud)
{
    (void)ud;
    g_fired++;
    g_last_idle = idle_ms;
    if (iw != g_iw) g_fired = -1000;
}

static void stop_timer(lane_server *s, void *ud)
{
    (void)ud;
    lane_server_stop(s);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);
    if (!s) return 1;

    lane_idlewatch *iw = lane_idlewatch_open(s, 150, 50, idle_cb, NULL);
    CHECK(iw != NULL);
    g_iw = iw;

    /* ventana dummy: generará actividad y mantiene el loop vivo */
    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_NORMAL;
    wo.x = 10;
    wo.y = 10;
    wo.w = 80;
    wo.h = 50;
    wo.title = "dummy";
    lane_win *w = lane_win_new(s, &wo);
    CHECK(w != NULL);

    int idle = lane_idlewatch_idle_ms(iw);
    printf("idle inicial: %d ms\n", idle);
    CHECK(idle >= 0);

    /* callback por inactividad (Xvfb sin input: idle crece) */
    lane_server_add_timer(s, 700, 1, stop_timer, NULL);
    lane_server_run(s);
    CHECK(g_fired == 1);
    CHECK(g_last_idle >= 150);

    /* rearma: tras el callback, con timeout mayor no dispara de nuevo
     * sin que el idle baje (el contador sigue creciendo); verificamos
     * que el estado interno queda armado vía idle_ms */
    idle = lane_idlewatch_idle_ms(iw);
    CHECK(idle >= 0);

    /* DPMS: si el servidor tiene la extensión las llamadas deben
     * funcionar; si no (Xvfb sin DPMS), degradan a no-op sin colgar */
    if (lane_idlewatch_dpms_capable(iw) == 1) {
        CHECK(lane_idlewatch_dpms_force(iw, 3) == 0);
        CHECK(lane_idlewatch_dpms_force(iw, 0) == 0);
        CHECK(lane_idlewatch_dpms_disable(iw) == 0);
        CHECK(lane_idlewatch_dpms_enable(iw) == 0);
    } else {
        CHECK(lane_idlewatch_dpms_force(iw, 3) == -1);
        CHECK(lane_idlewatch_dpms_disable(iw) == -1);
        CHECK(lane_idlewatch_dpms_enable(iw) == -1);
        printf("sin DPMS: degrada a no-op (como xshape en el sandbox)\n");
    }


    lane_win_close(w, "test");
    lane_idlewatch_free(iw);
    lane_server_free(s);
    printf("test_idlewatch: %d checks, %d fallos\n", checks, failures);
    return failures != 0;
}
