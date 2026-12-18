#ifndef LANE_XDND_H
#define LANE_XDND_H

#include "lane/window.h"

#ifdef __cplusplus
extern "C" {
#endif

/* XDND 5 (drag & drop) sobre la conexion del server (brecha B1).
 *
 * Target: lane_xdnd_set_target marca la ventana con XdndAware y
 * registra los tipos que acepta; al soltar, drop() recibe los datos
 * (via XdndSelection; sin INCR, tope practico ~1 MB).
 *
 * Source: lane_xdnd_drag_start agarra el puntero y sigue el protocolo
 * hasta XdndFinished (o abort con lane_xdnd_drag_cancel). Los datos
 * se entregan via SelectionRequest sobre la propia ventana origen.
 *
 * Los hooks de eventos los llama lane_win_dispatch (ClientMessage,
 * Motion, ButtonRelease, SelectionNotify/Request). */

typedef void (*lane_xdnd_drop_fn)(lane_win *w, const char *type,
                                  const char *data, size_t len,
                                  double x, double y, void *ud);

void lane_xdnd_set_target(lane_win *w, const char *const *types,
                          int ntypes, lane_xdnd_drop_fn drop, void *ud);
void lane_xdnd_clear_target(lane_win *w);

typedef void (*lane_xdnd_done_fn)(int accepted, void *ud);

/* Inicia un drag desde la ventana origen. data/len es la carga a
 * entregar (se copia). on_done recibe 1 si el target acepto. */
void lane_xdnd_drag_start(lane_win *src, const char *const *types,
                          int ntypes, const char *data, size_t len,
                          lane_xdnd_done_fn on_done, void *ud);
void lane_xdnd_drag_cancel(void);
int lane_xdnd_drag_active(void);

/* Hooks internos desde window.c. */
void lane_xdnd_on_motion(lane_win *w, double root_x, double root_y,
                         long long time_ms);
void lane_xdnd_on_release(lane_win *w, int button, long long time_ms);
void lane_xdnd_on_client_message(lane_win *w, void *ev);
void lane_xdnd_on_selection_notify(lane_win *w, void *ev);
void lane_xdnd_on_selection_request(lane_win *w, void *ev);

#ifdef __cplusplus
}
#endif

#endif
