#ifndef LANE_SERVER_H
#define LANE_SERVER_H

#include <xcb/xcb.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lane_server lane_server;
typedef struct lane_win lane_win;

typedef void (*lane_server_timer_cb)(lane_server *s, void *ud);
typedef void (*lane_server_fd_cb)(lane_server *s, int fd, void *ud);
typedef void (*lane_server_trigger_cb)(lane_server *s, const char *cmd,
                                       void *ud);
typedef void (*lane_server_root_ev_cb)(lane_server *s, int etype,
                                       xcb_generic_event_t *ev, void *ud);

lane_server *lane_server_open(const char *disp);
void lane_server_free(lane_server *s);

xcb_connection_t *lane_server_conn(const lane_server *s);
xcb_screen_t *lane_server_screen(const lane_server *s);
xcb_visualtype_t *lane_server_visual(lane_server *s);
int lane_server_fd(const lane_server *s);
xcb_window_t lane_server_root(const lane_server *s);
xcb_atom_t lane_server_atom(lane_server *s, const char *name);

void lane_server_add_window(lane_server *s, lane_win *w);
void lane_server_remove_window(lane_server *s, lane_win *w);
int lane_server_window_count(const lane_server *s);
lane_win *lane_server_window_at(lane_server *s, int idx);

void lane_server_block_input(lane_server *s, int ms);
int lane_server_input_blocked(const lane_server *s);
/* ms (monótono) del último evento de input procesado: Key/Button/Motion/
 * Enter/Leave; se inicializa al abrir. La usa lane_idlewatch como
 * fallback cuando MIT-SCREEN-SAVER no está disponible. */
long long lane_server_last_input_ms(const lane_server *s);
int lane_server_query_pointer(lane_server *s, int *root_x, int *root_y);

int lane_server_add_timer(lane_server *s, int delay_ms, int one_shot,
                          lane_server_timer_cb cb, void *ud);
int lane_server_add_timeout(lane_server *s, int delay_ms,
                            lane_server_timer_cb cb, void *ud);
void lane_server_flush(lane_server *s);
void lane_server_del_timer(lane_server *s, int id);
void lane_server_cancel_all_timers(lane_server *s);

int lane_server_add_fd(lane_server *s, int fd, lane_server_fd_cb cb,
                       void *ud);
void lane_server_del_fd(lane_server *s, int handle);

void lane_server_watch_trigger(lane_server *s, const char *path,
                               lane_server_trigger_cb cb, void *ud);
void lane_server_on_root_event(lane_server *s, lane_server_root_ev_cb cb,
                               void *ud);
/* Hook para TODOS los eventos X (se llama antes del dispatch por
 * ventana). Para utilidades fuera del árbol de ventanas (selecciones,
 * …). Evitar trabajo pesado: se llama por cada evento. */
void lane_server_set_event_hook(lane_server *s, lane_server_root_ev_cb cb,
                                void *ud);
/* Una pasada del loop: procesa eventos pendientes y timers. Para
 * embedders y tests; lane_server_run la usa internamente. */
int lane_server_pump(lane_server *s);

void lane_server_stop(lane_server *s);
void lane_server_run(lane_server *s);

#ifdef __cplusplus
}
#endif

#endif
