#ifndef LANE_UDEV_MONITOR_H
#define LANE_UDEV_MONITOR_H

#include "lane/server.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Monitor de eventos udev via libudev (lib/udev_monitor.lua). Se
 * conecta al netlink de udev, filtra por subsystem/devtype y entrega
 * los eventos al event loop del server. Sin polling.
 *
 * libudev se carga con dlopen: si no esta instalada, new devuelve
 * NULL con un warning y el consumidor sigue vivo (fail-soft). */

typedef struct lane_udev lane_udev;

typedef void (*lane_udev_cb)(const char *action, const char *devtype,
                             const char *devnode, const char *sysname,
                             void *ud);

/* devtype NULL = todos los del subsystem. subsystem NULL = todos. */
lane_udev *lane_udev_monitor_new(lane_server *s, const char *subsystem,
                                 const char *devtype, lane_udev_cb cb,
                                 void *ud);
void lane_udev_close(lane_udev *h);
int lane_udev_fd(const lane_udev *h);

#ifdef __cplusplus
}
#endif

#endif
