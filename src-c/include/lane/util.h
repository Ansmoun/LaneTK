#ifndef LANE_UTIL_H
#define LANE_UTIL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Utilidades sin dependencias (lib/helpers/util.lua). */

/* Recorta espacios en blanco al inicio y final (in place). */
char *lane_util_trim(char *s);

/* Lee un archivo completo; malloc'd (liberar con free), NULL si no
 * existe o no se puede abrir. max <= 0 = 4 MB de tope. */
char *lane_util_read_file(const char *path, size_t max);

/* Escribe un archivo (sobrescribe). 0 = ok, -1 = fallo. */
int lane_util_write_file(const char *path, const char *content);

/* Ejecuta un comando shell y devuelve stdout malloc'd ("" si falla).
 * BLOQUEA: solo para comandos rapidos (<50 ms). */
char *lane_util_shell_once(const char *cmd);

/* Lista los basenames con la extension dada (ext NULL o "" =
 * todos), sin "README", ordenados. Devuelve un array malloc'd de
 * strings malloc'd con *n entradas; liberar cada string y el array.
 * NULL si el dir no existe. */
char **lane_util_list_files(const char *dir, const char *ext, int *n);

#ifdef __cplusplus
}
#endif

#endif
