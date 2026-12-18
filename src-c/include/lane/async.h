#ifndef LANE_ASYNC_H
#define LANE_ASYNC_H

#include "lane/server.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Ejecucion de comandos en background sin bloquear el event loop
 * (lib/helpers/async.lua). El hijo corre sh -c cmd con stdout en un
 * pipe registrado en el server; al cerrarse el pipe se recoge el
 * exit code y se llama al callback en contexto normal.
 *
 * timeout_ms > 0: si el comando no termina en ese tiempo, SIGTERM y
 * luego SIGKILL, y el callback llega con code = -1. */

typedef struct lane_async lane_async;

typedef void (*lane_async_cb)(int code, const char *out, void *ud);

/* cmd == NULL o vacio: cb(-1, "", ...) inmediato. */
lane_async *lane_async_run(lane_server *s, const char *cmd,
                           int timeout_ms, lane_async_cb cb, void *ud);

/* Mata el hijo si sigue vivo; el callback llega con code = -1.
 * NO llama al callback si ya fue llamado. */
void lane_async_cancel(lane_async *a);

#ifdef __cplusplus
}
#endif

#endif
