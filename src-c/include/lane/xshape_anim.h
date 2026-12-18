#ifndef LANE_XSHAPE_ANIM_H
#define LANE_XSHAPE_ANIM_H

#include "lane/server.h"
#include "lane/window.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Reveal de cortina con XShape (lib/xshape_anim.lua): la ventana se
 * descubre de abajo hacia arriba con rects redondeados animados por
 * el timer del server. Sin gate: si el consumidor quiere degradar a
 * snap, decide antes de llamar a show/hide. */

typedef struct lane_xshape_anim lane_xshape_anim;

/* ms <= 0 = 240, steps <= 0 = 16, radius < 0 = 12. Devuelve NULL si
 * win no es valido. Aplica la mascara oculta (reset) al crear. */
lane_xshape_anim *lane_xshape_anim_attach(lane_server *s, lane_win *win,
                                          int w, int h, int radius, int ms,
                                          int steps);
void lane_xshape_anim_free(lane_xshape_anim *a);

/* done(win_id, ud) se llama al terminar (tambien en snap). */
void lane_xshape_anim_show(lane_xshape_anim *a, void (*done)(void *ud),
                           void *ud);
void lane_xshape_anim_hide(lane_xshape_anim *a, void (*done)(void *ud),
                           void *ud);
void lane_xshape_anim_snap(lane_xshape_anim *a, int to,
                           void (*done)(void *ud), void *ud);
void lane_xshape_anim_reset(lane_xshape_anim *a);
int lane_xshape_anim_visible(const lane_xshape_anim *a);

#ifdef __cplusplus
}
#endif

#endif
