#ifndef LANE_SIGNAL_H
#define LANE_SIGNAL_H

#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Watch de senales POSIX via signalfd, al estilo de lib/signal.lua:
 * la senal se bloquea con sigprocmask para que el kernel NO la
 * entregue a un handler y llegue drenada por el event loop. */

#define LANE_SIGHUP 1
#define LANE_SIGUSR1 10
#define LANE_SIGUSR2 12
#define LANE_SIGTERM 15

/* Devuelve el fd del signalfd, o -1. */
int lane_signal_watch(lane_server *s, int signum, void (*cb)(void *ud),
                      void *ud);
int lane_signal_send(int pid, int signum);
int lane_signal_self_pid(void);

#ifdef __cplusplus
}
#endif

#endif
