#ifndef LANE_INOTIFY_H
#define LANE_INOTIFY_H

#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Observador de archivos via inotify(7), integrado al event loop del
 * server (srv:add_fd), al estilo de lib/inotify.lua. */

#define LANE_IN_ACCESS 0x00000001u
#define LANE_IN_MODIFY 0x00000002u
#define LANE_IN_ATTRIB 0x00000004u
#define LANE_IN_CLOSE_WRITE 0x00000008u
#define LANE_IN_CLOSE_NOWRITE 0x00000010u
#define LANE_IN_OPEN 0x00000020u
#define LANE_IN_MOVED_FROM 0x00000040u
#define LANE_IN_MOVED_TO 0x00000080u
#define LANE_IN_CREATE 0x00000100u
#define LANE_IN_DELETE 0x00000200u
#define LANE_IN_DELETE_SELF 0x00000400u
#define LANE_IN_MOVE_SELF 0x00000800u

typedef struct lane_inotify lane_inotify;

/* name es NULL para eventos sin nombre (sobre el path vigilado).
 * Solo valido durante el callback. */
typedef void (*lane_inotify_cb)(const char *name, void *ud);

/* mask 0 = MODIFY | CLOSE_WRITE. Devuelve NULL si fallo. */
lane_inotify *lane_inotify_watch(lane_server *s, const char *path,
                                 unsigned mask, lane_inotify_cb cb, void *ud);
void lane_inotify_close(lane_inotify *h);
int lane_inotify_fd(const lane_inotify *h);

#ifdef __cplusplus
}
#endif

#endif
