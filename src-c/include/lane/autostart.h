#ifndef LANE_AUTOSTART_H
#define LANE_AUTOSTART_H

#ifdef __cplusplus
extern "C" {
#endif

/* Autostart de daemons de sesion, al estilo de lib/autostart.lua:
 * cada entry se lanza con fork + sh -c, reparentada a init, con la
 * salida en /tmp/lanetk-<name>.log para poder diagnosticar. */

typedef struct {
    const char *name;    /* para el log; NULL = "daemon" */
    const char *cmd;     /* comando a ejecutar via sh -c */
    int delay_ms;        /* espera previa al lanzamiento */
    int wait_x;          /* esperar a que $DISPLAY responda */
} lane_autostart_entry;

/* 1 si hay un servidor X en $DISPLAY (o en disp), 0 si no. */
int lane_autostart_wait_x(const char *disp, int timeout_ms);

/* Lanza las n entries. Devuelve cuantos procesos se lanzaron. */
int lane_autostart_run(const lane_autostart_entry *entries, int n);

#ifdef __cplusplus
}
#endif

#endif
