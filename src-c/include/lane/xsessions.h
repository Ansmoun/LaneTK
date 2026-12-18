#ifndef LANE_XSESSIONS_H
#define LANE_XSESSIONS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sesiones graficas de /usr/share/xsessions y $HOME/.local/share/
 * xsessions (el usuario gana), al estilo de lib/xsessions.lua.
 * Parseo .desktop tolerante y fail-soft: entrada corrupta = se
 * ignora, jamas crash. */

typedef struct {
    char *id;       /* basename sin .desktop */
    char *name;
    char *exec;
    char *comment;
    char *path;
} lane_xsession;

typedef struct {
    lane_xsession *items;
    int n;
} lane_xsession_list;

/* Lista ordenada por nombre (case-insensitive), dedupe por id.
 * Devuelve NULL si no hay nada legible. Liberar con
 * lane_xsessions_free. */
lane_xsession_list *lane_xsessions_list(void);
void lane_xsessions_free(lane_xsession_list *l);

/* Comando para greetd start_session: "startx" a secas (el WM lo
 * elige ~/.xinitrc -> bin/lanetk-session leyendo ~/.config/lanetk/wm).
 * NULL si el id no corresponde a ninguna sesion. */
const char *lane_xsessions_build_command(const char *id);

#ifdef __cplusplus
}
#endif

#endif
