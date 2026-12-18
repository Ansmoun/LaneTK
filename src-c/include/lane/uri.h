#ifndef LANE_URI_H
#define LANE_URI_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Conversion entre paths y URIs file:// segun el estandar
 * freedesktop de thumbnails (lib/uri.lua).
 *
 * Reglas de encoding:
 *   * El path debe ser absoluto; relativo es error.
 *   * Percent-encode de TODO byte fuera de [A-Za-z0-9-._~/].
 *   * Byte a byte (no char a char) para no romper UTF-8.
 *   * Sin doble decodificacion: "%20" en disco -> "%2520" en URI. */

/* Devuelve "file:///..." malloc'd (liberar con free) o NULL. */
char *lane_uri_file_uri(const char *path);

/* Inverso. Acepta "file:///..." y "file://localhost/...". Rechaza
 * hosts remotos. Devuelve path malloc'd o NULL. */
char *lane_uri_to_path(const char *uri);

/* MD5 en hex minusculas (32 chars + NUL) del buffer. */
void lane_uri_md5(const void *data, size_t len, char hex[33]);

/* MD5 de un string NUL-terminado. */
void lane_uri_md5_str(const char *s, char hex[33]);

#ifdef __cplusplus
}
#endif

#endif
