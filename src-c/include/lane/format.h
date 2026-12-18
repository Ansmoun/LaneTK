#ifndef LANE_FORMAT_H
#define LANE_FORMAT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Formateadores de valores (lib/helpers/format.lua). Escriben en el
 * buffer del caller; siempre NUL-terminado. */

void lane_format_mb(long long kb, char *out, size_t outsz);
void lane_format_bytes(long long b, char *out, size_t outsz);
void lane_format_speed(long long bps, char *out, size_t outsz);
void lane_format_uptime(long long secs, char *out, size_t outsz);

/* "Domingo, 20 de septiembre de 2026". */
void lane_format_date(char *out, size_t outsz);

/* Saludo segun la hora (6-11 manana, 12-19 tarde, resto noche). */
void lane_format_greeting(int hour, char *out, size_t outsz);

#ifdef __cplusplus
}
#endif

#endif
