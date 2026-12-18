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

/* Autostart del spec XDG (B10): lanza los *.desktop de
 * user_dir (NULL → ~/.config/autostart) y de system_dir (NULL →
 * /etc/xdg/autostart); un basename presente en ambos se lanza solo
 * desde el dir de usuario. Respeta Hidden, NotShowIn/OnlyShowIn
 * (LAne = "LANE") y X-GNOME-Autostart-enabled=false. Devuelve
 * cuántos lanzó. */
int lane_autostart_xdg(const char *user_dir, const char *system_dir);

#ifdef __cplusplus
}
#endif

#endif
