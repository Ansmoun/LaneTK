#ifndef LANE_POPOVER_H
#define LANE_POPOVER_H

#include "lane/draw.h"
#include "lane/server.h"
#include "lane/widget.h"
#include "lane/window.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Popover: ventana flotante ligera, anclada a una posicion de pantalla
 * o a un rect de anclaje (arriba/abajo centrado). Cierra con click
 * izquierdo dentro, Escape, o lane_popover_close. Al estilo del widget
 * Lua lib/widgets/popover.lua. */

typedef struct lane_popover lane_popover;

typedef void (*lane_popover_close_fn)(lane_popover *p, void *ud);

typedef struct {
    int x, y;          /* esquina sup-izq deseada (modo suelto) */
    int has_anchor;    /* 1 = anclar a anchor_* en vez de x/y */
    int anchor_x, anchor_y, anchor_w, anchor_h; /* rect absoluto */
    const char *side;  /* "above" (default) | "below" */
    int gap;           /* default 3 */
    int width;         /* default 240 */
    int height;        /* default 120 */
    int edge_inset;    /* clamp a borde de pantalla; default 0 */
    double radius;     /* default 8 */
    lane_color bg;     /* default gris oscuro */
    lane_color border;
    int has_border;
    lane_widget *root; /* contenido opcional (se dibuja sobre el bg) */
    lane_popover_close_fn on_close;
    void *ud;
} lane_popover_opts;

/* Crea y muestra el popover. Devuelve NULL si fallo la ventana. */
lane_popover *lane_popover_show(lane_server *s, const lane_popover_opts *opts);
void lane_popover_close(lane_popover *p);
void lane_popover_free(lane_popover *p);
int lane_popover_visible(const lane_popover *p);
lane_win *lane_popover_window(const lane_popover *p);

/* Clamp puro al bounding de monitores (testeable sin X). */
void lane_popover_clamp(int w, int h, int inset, int *x, int *y);

#ifdef __cplusplus
}
#endif

#endif
