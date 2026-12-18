#ifndef LANE_THUMBS_H
#define LANE_THUMBS_H

#include <cairo/cairo.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Cache de thumbnails freedesktop (lib/thumbs.lua):
 * ~/.cache/thumbnails/<bucket>/<md5(uri)>.png con metadata
 * Thumb::URI / Thumb::MTime y fail-marker <hash>.png.fail.
 *
 * Desviacion del Lua congelado: sin gdk-pixbuf (decisión admin:
 * SVG puro). Decodifica PNG (cairo nativo) y SVG (resvg); cualquier
 * otro formato se marca con el fail-marker y devuelve error — los
 * consumidores verán un placeholder y jamás un crash. */

#define LANE_THUMB_NORMAL 128
#define LANE_THUMB_LARGE 256
#define LANE_THUMB_X_LARGE 512
#define LANE_THUMB_XX_LARGE 1024

/* Ruta al PNG cacheado; genera si hace falta. Devuelve path
 * malloc'd o NULL con mensaje en err. */
char *lane_thumbs_ensure(const char *src, const char *bucket, char *err,
                         size_t errsz);

/* ensure + carga del PNG cacheado como surface cairo (caller la
 * destruye). Si el cache está corrupto lo borra para regenerar. */
cairo_surface_t *lane_thumbs_surface(const char *src, const char *bucket,
                                     char *err, size_t errsz);

/* Path canonico del cache SIN generar ni comprobar. NULL si el
 * bucket es desconocido o el src no es hasheable. */
char *lane_thumbs_cache_path(const char *src, const char *bucket);

/* Lado mayor en px del bucket ("normal", "large", "x-large",
 * "xx-large"), o 0 si es desconocido. */
int lane_thumbs_bucket_side(const char *bucket);

/* Borra ~/.cache/thumbnails completo (comportamiento estandar de
 * los limpiadores del escritorio). 0 = ok. */
int lane_thumbs_clear(void);

#ifdef __cplusplus
}
#endif

#endif
