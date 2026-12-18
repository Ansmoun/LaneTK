#ifndef LANE_USOCK_H
#define LANE_USOCK_H

#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Servidor y cliente de sockets Unix (AF_UNIX, SOCK_STREAM), al
 * estilo de lib/unix_socket.lua: una linea de comando por conexion,
 * respuesta, cierre. Fail-soft: un cliente que se va no mata nada. */

/* handler: devuelve la respuesta (constante o buffer propio valido
 * durante la llamada) o NULL tras escribir el error en errbuf. */
typedef const char *(*lane_usock_handler)(const char *cmd,
                                          const char *args, void *ud,
                                          char *errbuf, size_t errsz);

typedef struct lane_usock lane_usock;

/* Servidor integrado al event loop del toolkit. */
lane_usock *lane_usock_server(lane_server *s, const char *path,
                              lane_usock_handler handler, void *ud);

/* Servidor manual (para clientes propios y tests): se atiende con
 * lane_usock_dispatch cuando el fd esta legible. */
lane_usock *lane_usock_server_manual(const char *path,
                                     lane_usock_handler handler, void *ud);
int lane_usock_fd(const lane_usock *u);
void lane_usock_dispatch(lane_usock *u);
void lane_usock_close(lane_usock *u);

/* Cliente bloqueante. Devuelve respuesta malloc'd (sin el \n final,
 * liberada por el caller) o NULL con mensaje en err. timeout_ms <= 0
 * = sin timeout. */
char *lane_usock_client(const char *path, const char *cmd, int timeout_ms,
                        char *err, size_t errsz);

#ifdef __cplusplus
}
#endif

#endif
