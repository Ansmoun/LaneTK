#include "lane/entry.h"

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static int submits, cancels, changes;
static void ev_submit(lane_entry *e, void *ud) { (void)e; (void)ud; submits++; }
static void ev_cancel(lane_entry *e, void *ud) { (void)e; (void)ud; cancels++; }
static void ev_change(lane_entry *e, void *ud) { (void)e; (void)ud; changes++; }

#define K_RETURN 0xff0d
#define K_ESCAPE 0xff1b
#define K_BKSP 0xff08
#define K_DEL 0xffff
#define K_LEFT 0xff51
#define K_RIGHT 0xff53
#define K_HOME 0xff50
#define K_END 0xff57

int main(void)
{
    lane_entry *e = lane_entry_new("DejaVu Sans 12");
    CHECK(e != NULL, "entry new");
    CHECK(!lane_entry_focused(e), "sin foco al inicio");

    lane_entry_set_events(e, ev_submit, ev_cancel, ev_change, NULL, NULL, NULL);
    lane_entry_set_text(e, "hola");
    CHECK(!strcmp(lane_entry_text(e), "hola"), "set_text");
    CHECK(changes == 1, "on_change en set_text");

    lane_entry_set_focused(e, 1);
    CHECK(lane_entry_key(e, 'x', 'x'), "insert consume tecla");
    CHECK(!strcmp(lane_entry_text(e), "holax"), "insert al final");
    lane_entry_key(e, K_LEFT, 0);
    lane_entry_key(e, 'y', 'y');
    CHECK(!strcmp(lane_entry_text(e), "holayx"), "insert en medio");

    lane_entry_key(e, K_BKSP, 0);
    CHECK(!strcmp(lane_entry_text(e), "holax"), "backspace UTF-8");

    lane_entry_set_text(e, "niño");
    lane_entry_key(e, K_LEFT, 0);
    lane_entry_key(e, K_BKSP, 0);
    CHECK(!strcmp(lane_entry_text(e), "nio"), "backspace borra ñ entero");

    lane_entry_set_text(e, "abc");
    lane_entry_key(e, K_HOME, 0);
    lane_entry_key(e, K_DEL, 0);
    CHECK(!strcmp(lane_entry_text(e), "bc"), "delete hacia adelante");
    lane_entry_key(e, K_END, 0);
    CHECK(!strcmp(lane_entry_text(e), "bc"), "end");

    lane_entry_key(e, K_RETURN, 0);
    CHECK(submits == 1, "submit en Return");
    lane_entry_key(e, K_ESCAPE, 0);
    CHECK(cancels == 1, "cancel en Escape");

    lane_entry_set_text(e, "secreto");
    lane_entry_select_all(e);
    lane_entry_key(e, 'z', 'z');
    CHECK(!strcmp(lane_entry_text(e), "z"), "seleccion reemplazada por tecla");

    lane_entry_set_text(e, "abc");
    lane_entry_set_focused(e, 0);
    CHECK(!lane_entry_key(e, 'z', 'z'), "sin foco no consume");

    lane_entry_set_mask(e, 1);
    lane_entry_set_text(e, "pass");
    CHECK(!strcmp(lane_entry_text(e), "pass"), "mask no cambia el texto real");

    lane_entry_set_placeholder(e, "buscar...");
    lane_entry_set_text(e, "");
    CHECK(!strcmp(lane_entry_text(e), ""), "texto vacio para placeholder");

    lane_entry_free(e);

    if (fails) { printf("%d fallos\n", fails); return 1; }
    printf("TODO OK\n");
    return 0;
}
