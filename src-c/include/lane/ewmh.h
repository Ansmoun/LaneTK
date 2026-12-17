#ifndef LANE_EWMH_H
#define LANE_EWMH_H

#include <xcb/xcb.h>
#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Lectura (y client messages) de propiedades EWMH del root y de las
 * ventanas, al estilo de lib/ewmh.lua. Los atomos se internan una
 * vez al construir la instancia. */

typedef struct lane_ewmh lane_ewmh;

typedef void (*lane_ewmh_prop_fn)(xcb_atom_t prop, xcb_window_t win,
                                  void *ud);

lane_ewmh *lane_ewmh_new(lane_server *s);
void lane_ewmh_free(lane_ewmh *e);

/* Nombre del WM activo via _NET_SUPPORTING_WM_CHECK; "" si no hay. */
const char *lane_ewmh_wm_name(lane_ewmh *e, char *buf, unsigned buflen);

/* Atomos _NET_SUPPORTED (max = tamanio del array). Devuelve cuantos. */
int lane_ewmh_supported(lane_ewmh *e, xcb_atom_t *out, int max);
int lane_ewmh_client_list(lane_ewmh *e, xcb_window_t *out, int max);
int lane_ewmh_client_list_stacking(lane_ewmh *e, xcb_window_t *out, int max);
xcb_window_t lane_ewmh_active_window(lane_ewmh *e);
long lane_ewmh_current_desktop(lane_ewmh *e);
long lane_ewmh_desktop_count(lane_ewmh *e);

/* Nombres de escritorios (strings \0-separados); copia hasta max.
 * Los strings son validos hasta el proximo call. */
int lane_ewmh_desktop_names(lane_ewmh *e, const char **out, int max);

/* _NET_WM_NAME con fallback a WM_NAME. 0 = ok. */
int lane_ewmh_window_name(lane_ewmh *e, xcb_window_t wid, char *buf,
                          unsigned buflen);

/* Client messages al root. Devuelven 1 si se enviaron. */
int lane_ewmh_set_current_desktop(lane_ewmh *e, unsigned n);
int lane_ewmh_activate_window(lane_ewmh *e, xcb_window_t wid,
                              unsigned source);
int lane_ewmh_close_window(lane_ewmh *e, xcb_window_t wid);

/* Escritorio de una ventana; -1 si no tiene (o sticky 0xFFFFFFFF). */
long lane_ewmh_window_desktop(lane_ewmh *e, xcb_window_t wid);
int lane_ewmh_move_window_to_desktop(lane_ewmh *e, xcb_window_t wid,
                                     unsigned n);

/* action: 0 = REMOVE, 1 = ADD, 2 = TOGGLE */
int lane_ewmh_wm_state(lane_ewmh *e, xcb_window_t wid, int action,
                       xcb_atom_t state1, xcb_atom_t state2);

/* Suscripcion a PropertyNotify del root. Devuelve id >= 0, o -1. */
int lane_ewmh_subscribe(lane_ewmh *e, lane_ewmh_prop_fn cb, void *ud);
void lane_ewmh_unsubscribe(lane_ewmh *e, int id);

#ifdef __cplusplus
}
#endif

#endif
