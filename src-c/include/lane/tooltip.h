#ifndef LANE_TOOLTIP_H
#define LANE_TOOLTIP_H

#include "lane/draw.h"
#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Tooltip flotante override-redirect, al estilo del widget Lua
 * lib/widgets/tooltip.lua: burbuja redondeada sin input (pass-through),
 * anclada a una posicion de pantalla, con clamp al bounding de
 * todos los monitores. */

typedef struct lane_tooltip lane_tooltip;

lane_tooltip *lane_tooltip_new(lane_server *s);
void lane_tooltip_free(lane_tooltip *t);

void lane_tooltip_set_font(lane_tooltip *t, const char *font_desc);
void lane_tooltip_set_colors(lane_tooltip *t, lane_color bg, lane_color fg,
                             lane_color border);
void lane_tooltip_set_radius(lane_tooltip *t, double radius);
void lane_tooltip_set_max_width(lane_tooltip *t, int max_w);

/* Muestra el tooltip con la esquina sup-izq en (x, y) (se clampan a
 * pantalla). Cierra el anterior si seguia visible. */
void lane_tooltip_show(lane_tooltip *t, const char *text, int x, int y);
void lane_tooltip_close(lane_tooltip *t);
int lane_tooltip_visible(const lane_tooltip *t);

/* Clamp puro (sin X): ajusta x/y para que el rect w*h quepa dentro
 * del bounding de los monitores reportados por lane_screens_list. */
void lane_tooltip_clamp(int w, int h, int inset, int *x, int *y);

#ifdef __cplusplus
}
#endif

#endif
