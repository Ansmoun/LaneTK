#ifndef LANE_IDLEWATCH_H
#define LANE_IDLEWATCH_H

#include "lane/server.h"

/* lane/idlewatch — tiempo de inactividad y DPMS (B4).
 *
 * idle: XScreenSaver vía dlopen de libxcb-screensaver si existe; si no,
 * fallback interno (último evento de input procesado por lane_server).
 * DPMS: dlopen de libxcb-dpms; sin ella capable=0 y el resto -1.
 */

typedef struct lane_idlewatch lane_idlewatch;

typedef void (*lane_idlewatch_cb)(lane_idlewatch *iw, int idle_ms, void *ud);

/* timeout_ms: inactividad que dispara el callback (una vez; se rearma
 * al volver la actividad). interval_ms 0 → 1000. */
lane_idlewatch *lane_idlewatch_open(lane_server *s, int timeout_ms,
                                    int interval_ms,
                                    lane_idlewatch_cb cb, void *ud);
void lane_idlewatch_free(lane_idlewatch *iw);

/* ms de inactividad; -1 sin ninguna fuente disponible. */
int lane_idlewatch_idle_ms(lane_idlewatch *iw);

/* DPMS: level 0=On 1=Standby 2=Suspend 3=Off. Devuelve 0 OK. */
int lane_idlewatch_dpms_force(lane_idlewatch *iw, int level);
int lane_idlewatch_dpms_enable(lane_idlewatch *iw);
int lane_idlewatch_dpms_disable(lane_idlewatch *iw);
int lane_idlewatch_dpms_capable(lane_idlewatch *iw);

#endif
