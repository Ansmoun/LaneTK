#ifndef LANE_IMAGES_H
#define LANE_IMAGES_H

#include <cairo/cairo.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* API unificada de imagenes (lib/images.lua): decodificar, escalar,
 * leer cabeceras, con cache LRU en memoria de presupuesto en bytes
 * (surface ARGB32 = 4 bytes por pixel).
 *
 * Formatos: PNG (cairo nativo) y SVG (resvg). Sin gdk-pixbuf por
 * decision admin (SVG puro); JPEG/WebP quedan como extension futura
 * y devuelven error fail-soft. */

/* Decode a tamano natural. Surface malloc'd, la destruye el caller. */
cairo_surface_t *lane_images_decode(const char *path, char *err,
                                    size_t errsz);

/* Decode con aspect-fit al rect pedido. */
cairo_surface_t *lane_images_decode_scaled(const char *path, double w,
                                           double h, char *err,
                                           size_t errsz);

/* Solo cabecera, sin decodificar ni un pixel. PNG (IHDR) por ahora;
 * -1 si no es un PNG legible. */
int lane_images_info(const char *path, int *w, int *h);

/* decode_scaled con cache LRU (budget_bytes <= 0 = 64 MB). La
 * surface devuelta es prestada del cache: NO destruir; puede quedar
 * invalidada por lane_images_clear. */
cairo_surface_t *lane_images_surface(const char *path, double w, double h,
                                     char *err, size_t errsz);

void lane_images_configure(long long budget_bytes);
void lane_images_clear(void);
void lane_images_stats(long long *bytes, int *items, long long *evictions);

#ifdef __cplusplus
}
#endif

#endif
