#ifndef LANE_POLL_H
#define LANE_POLL_H

#ifdef __cplusplus
extern "C" {
#endif

/* poll(2) fail-soft, al estilo de lib/poll.lua. */

#define LANE_POLLIN   0x0001
#define LANE_POLLOUT  0x0004
#define LANE_POLLERR  0x0008
#define LANE_POLLHUP  0x0010
#define LANE_POLLNVAL 0x0020

typedef struct {
    int ready;   /* revents != 0: hay algo que hacer */
    int broken;  /* HUP | ERR | NVAL: dejar de usar el fd */
} lane_poll_fdres;

/* 1 = legible, 0 = timeout, -1 = error de poll. *broken marca
 * HUP/ERR/NVAL: el consumidor debe dejar de usar el fd. Caso tipico:
 * la conexion X se cerro con XKillClient y poll devuelve
 * POLLIN|POLLHUP en cada llamada; sin el flag broken el loop gira
 * al 100% de CPU. broken puede ser NULL. */
int lane_poll_wait_readable(int fd, int timeout_ms, int *broken);

/* Multi-fd. res debe tener espacio para n entradas. first_broken es
 * 1 SOLO cuando el PRIMER fd (por convencion, la conexion X) esta
 * en HUP/ERR/NVAL: un PTY o signalfd que se cierra NO debe tumbar
 * el server; su callback se encarga. Devuelve 0 = ok, -1 = error. */
int lane_poll_wait_multi(const int *fds, int n, int timeout_ms,
                         lane_poll_fdres *res, int *any_readable,
                         int *first_broken);

#ifdef __cplusplus
}
#endif

#endif
