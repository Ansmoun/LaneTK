#ifndef LANE_OSD_H
#define LANE_OSD_H

#include "lane/server.h"
#include "lane/window.h"

/* lane/osd — OSD global de volumen/brillo (B7).
 *
 * Overlay override-redirect abajo al centro de la pantalla: barra de
 * progreso + etiqueta opcional. lane_osd_show reinicia el timeout; el
 * overlay se destruye al vencer (no toma input: shape de input vacío).
 */

typedef struct lane_osd lane_osd;

typedef struct {
    int w, h;             /* 0 → 320x56 */
    int timeout_ms;       /* 0 → 1200 */
    const char *font;     /* NULL → "DejaVu Sans 11" */
    lane_color bg, fg, accent, track;
    int bottom_margin;    /* 0 → 48 */
} lane_osd_cfg;

lane_osd *lane_osd_open(lane_server *s, const lane_osd_cfg *cfg);
void lane_osd_free(lane_osd *o);

/* pct 0..100 (se satura). label puede ser NULL. Devuelve 0 OK. */
int lane_osd_show(lane_osd *o, int pct, const char *label);

int lane_osd_visible(const lane_osd *o);
lane_win *lane_osd_window(const lane_osd *o);
int lane_osd_pct(const lane_osd *o);

#endif
