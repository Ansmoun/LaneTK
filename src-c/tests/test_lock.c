/* test_lock — overlay de bloqueo: verificación, fallos y desbloqueo. */

#include "lane/lock.h"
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

#define K_RETURN 0xff0du
#define K_ESCAPE 0xff1bu
#define K_BACKSPACE 0xff08u

static int g_verify_calls = 0;
static const char *g_good_pass = "correcta";
static int fake_verify(const char *user, const char *pass, void *ud)
{
    (void)ud;
    g_verify_calls++;
    int cu = user ? strcmp(user, "tester") : -1;
    int cp = pass ? strcmp(pass, g_good_pass) : -1;
    (void)cu;
    (void)cp;
    return cu == 0 && cp == 0;
}

static int g_unlock_calls = 0;
static lane_lock *g_last_unlocked = NULL;
static void on_unlock(lane_lock *l, void *ud)
{
    (void)ud;
    g_unlock_calls++;
    g_last_unlocked = l;
}

static void send_text(lane_lock *l, const char *text)
{
    for (const char *p = text; *p; p++)
        lane_lock_key(l, (uint32_t)(unsigned char)*p, (char[]){*p, 0});
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);
    if (!s) return 1;

    lane_lock_cfg cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.user = "tester";
    cfg.verify = fake_verify;
    cfg.on_unlock = on_unlock;

    lane_lock *l = lane_lock_show(s, &cfg);
    CHECK(l != NULL);
    CHECK(lane_lock_visible(l));
    CHECK(lane_lock_attempts(l) == 0);
    lane_win *w = lane_lock_window(l);
    CHECK(w != NULL);

    /* password incorrecta */
    send_text(l, "mala");
    lane_lock_key(l, K_RETURN, NULL);
    CHECK(g_verify_calls == 1);
    CHECK(lane_lock_attempts(l) == 1);
    CHECK(lane_lock_visible(l));
    CHECK(g_unlock_calls == 0);

    /* backspace sobre vacío no revienta */
    lane_lock_key(l, K_BACKSPACE, NULL);

    /* ESC limpia (no cierra) */
    send_text(l, "xy");
    lane_lock_key(l, K_ESCAPE, NULL);
    CHECK(lane_lock_visible(l));
    CHECK(g_verify_calls == 1);

    /* password correcta → on_unlock + overlay destruido */
    send_text(l, g_good_pass);
    lane_lock_key(l, K_RETURN, NULL);
    CHECK(g_verify_calls == 2);
    CHECK(g_unlock_calls == 1);
    CHECK(g_last_unlocked == l);
    CHECK(!lane_lock_visible(l));
    CHECK(lane_lock_window(l) == NULL);

    /* keys tras desbloqueo: ignoradas */
    lane_lock_key(l, (uint32_t)(unsigned char)'x', "x");
    CHECK(g_verify_calls == 2);

    lane_lock_free(l);

    /* cfg inválida: sin verify → NULL */
    lane_lock_cfg bad_cfg;
    memset(&bad_cfg, 0, sizeof bad_cfg);
    CHECK(lane_lock_show(s, &bad_cfg) == NULL);
    CHECK(lane_lock_show(s, NULL) == NULL);

    /* segundo lock (default user por uid) y free con overlay vivo */
    lane_lock *l2 = lane_lock_show(s, &cfg);
    CHECK(l2 != NULL);
    CHECK(lane_lock_visible(l2));
    lane_lock_free(l2);

    lane_server_free(s);
    printf("test_lock: %d checks, %d fallos\n", checks, failures);
    return failures != 0;
}
