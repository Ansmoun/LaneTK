/* test_clipboard — lane/clipboard (B10) en Xvfb.
 *
 * Dos conexiones X (dos lane_server) en el mismo proceso:
 * A toma ownership de CLIPBOARD, B (poller) recibe el texto;
 * después B toma PRIMARY y A lo recibe. Historial, dedupe y
 * recuperación por parte del dueño.
 */

#include "lane/clipboard.h"
#include "lane/server.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_fail = 0, g_n = 0;

#define CHECK(cond) do { \
    g_n++; \
    if (!(cond)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        g_fail++; \
    } else { \
        printf("%d ok\n", g_n); \
    } \
} while (0)

static char g_cb_last[4096];
static int g_cb_hits = 0;

static void on_clip(const lane_clip_entry *e, void *ud)
{
    (void)ud;
    snprintf(g_cb_last, sizeof g_cb_last, "%s", e->text);
    g_cb_hits++;
}

static lane_clip *g_a, *g_b;

/* bombea ambas conexiones: el dueño necesita su event loop para
 * contestar el SelectionRequest. */
static void pump_ms(lane_clip *c, int ms)
{
    lane_clip *o = c == g_a ? g_b : g_a;
    for (int t = 0; t < ms; t += 25) {
        lane_clip_pump(o);
        lane_clip_pump(c);
        usleep(25000);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    lane_server *sa = lane_server_open(NULL);
    if (!sa) {
        printf("SKIP: sin display\n");
        return 77;
    }
    lane_server *sb = lane_server_open(NULL);
    CHECK(sb != NULL);

    lane_clip *a = lane_clip_new(sa, on_clip, NULL);
    lane_clip *b = lane_clip_new(sb, on_clip, NULL);
    g_a = a;
    g_b = b;
    CHECK(a != NULL && b != NULL);
    lane_clip_set_interval(a, 50);
    lane_clip_set_interval(b, 50);

    /* A toma CLIPBOARD; B debe recibir "hola mundo" */
    CHECK(lane_clip_own(a, LANE_CLIPBOARD, "hola mundo") == 0);
    CHECK(lane_clip_owned_by_us(a, LANE_CLIPBOARD));
    pump_ms(b, 700);
    CHECK(g_cb_hits >= 1);
    CHECK(strcmp(g_cb_last, "hola mundo") == 0);
    CHECK(strcmp(lane_clip_last(b, LANE_CLIPBOARD), "hola mundo") == 0);
    CHECK(lane_clip_history_count(b) == 1);

    /* dedupe: mismo texto de nuevo → no duplica */
    lane_clip_own(a, LANE_CLIPBOARD, "hola mundo");
    pump_ms(b, 700);
    CHECK(lane_clip_history_count(b) == 1);

    /* texto nuevo → historial 2, más nuevo primero */
    lane_clip_own(a, LANE_CLIPBOARD, "segunda entrada");
    pump_ms(b, 700);
    CHECK(lane_clip_history_count(b) == 2);
    lane_clip_entry hist[8];
    int nh = lane_clip_history(b, hist, 8);
    CHECK(nh == 2);
    CHECK(strcmp(hist[0].text, "segunda entrada") == 0);
    CHECK(strcmp(hist[1].text, "hola mundo") == 0);
    CHECK(hist[0].selection == LANE_CLIPBOARD);

    /* B toma PRIMARY; A debe recibirla */
    CHECK(lane_clip_own(b, LANE_CLIP_PRIMARY, "primaria desde B") == 0);
    pump_ms(a, 700);
    CHECK(strcmp(lane_clip_last(a, LANE_CLIP_PRIMARY),
                 "primaria desde B") == 0);

    /* recuperación: B pide a A (dueño) el CLIPBOARD vía lane_clip_own
     * inverso no aplica; verificamos el requestor path: A conserva
     * ownership tras los requests. */
    CHECK(lane_clip_owned_by_us(a, LANE_CLIPBOARD));
    CHECK(!lane_clip_owned_by_us(a, LANE_CLIP_PRIMARY));

    /* texto vacío/longo no rompe */
    char big[4096];
    memset(big, 'x', sizeof big - 1);
    big[sizeof big - 1] = '\0';
    lane_clip_own(a, LANE_CLIPBOARD, big);
    pump_ms(b, 700);
    CHECK(strcmp(lane_clip_last(b, LANE_CLIPBOARD), big) == 0);

    lane_clip_free(a);
    lane_clip_free(b);
    lane_server_free(sa);
    lane_server_free(sb);

    printf(g_fail ? "test_clipboard: %d checks, %d fallos\n"
                  : "test_clipboard: %d checks, 0 fallos\n",
           g_n, g_fail);
    return g_fail ? 1 : 0;
}
