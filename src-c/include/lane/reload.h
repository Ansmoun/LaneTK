#ifndef LANE_RELOAD_H
#define LANE_RELOAD_H

#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Hot reload entre procesos via signalfd (SIGUSR1), al estilo de
 * lib/reload.lua: la senal se bloquea con sigprocmask y llega drenada
 * por el event loop en contexto normal, nunca en un handler. */

/* Registra cb (varios installs suman callbacks). El signalfd se crea
 * una sola vez por proceso. Devuelve el fd, o -1 si fallo. */
int lane_reload_install(lane_server *s, void (*cb)(void *ud), void *ud);

/* Envia SIGUSR1 a los procesos cuyo cmdline casa con apps/<x>.lua
 * (excepto este). Devuelve cuantos procesos fueron notificados. */
int lane_reload_broadcast(void);

/* Matcher del broadcast, expuesto para tests: cmdline es el buffer
 * de /proc/<pid>/cmdline (args separados por NUL). */
int lane_reload_cmdline_matches(const char *cmdline, size_t len);

#ifdef __cplusplus
}
#endif

#endif
