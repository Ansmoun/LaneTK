#ifndef LANE_CLIPBOARD_H
#define LANE_CLIPBOARD_H

#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* lane/clipboard (B10) — portapapeles con historial.
 *
 * Vigila PRIMARY y CLIPBOARD (poll del owner + ConvertSelection),
 * guarda un historial en memoria y puede tomar ownership para
 * restaurar entradas (targets TARGETS/UTF8_STRING/STRING/TEXT).
 * No soporta INCR: si el dueño responde INCR se descarta el trozo.
 */

#define LANE_CLIPBOARD 0
#define LANE_CLIP_PRIMARY 1
#define LANE_CLIP_TEXT_MAX 4096

typedef struct {
    int selection;               /* LANE_CLIPBOARD o LANE_CLIP_PRIMARY */
    char text[LANE_CLIP_TEXT_MAX];
    long long at_ms;             /* monótono del server no; epoch del host */
} lane_clip_entry;

/* Se llama cuando llega texto nuevo de una selección. */
typedef void (*lane_clip_change_fn)(const lane_clip_entry *e, void *ud);

typedef struct lane_clip lane_clip;

lane_clip *lane_clip_new(lane_server *s, lane_clip_change_fn cb, void *ud);
void lane_clip_free(lane_clip *c);

/* ms entre polls del owner (0 → 400). */
void lane_clip_set_interval(lane_clip *c, int ms);

/* Toma ownership de la selección con el texto dado. 0 = ok. */
int lane_clip_own(lane_clip *c, int selection, const char *text);
int lane_clip_owned_by_us(const lane_clip *c, int selection);

/* Fuerza un chequeo de owners + procesa eventos pendientes del
 * server (útil en tests; en producción el timer y el loop hacen). */
void lane_clip_pump(lane_clip *c);

int lane_clip_history_count(const lane_clip *c);
/* Copia las entradas más nuevas primero; devuelve cuántas. */
int lane_clip_history(const lane_clip *c, lane_clip_entry *out, int max);
/* Último texto visto de la selección, o NULL. */
const char *lane_clip_last(const lane_clip *c, int selection);

#ifdef __cplusplus
}
#endif

#endif
