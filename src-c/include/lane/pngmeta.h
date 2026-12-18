#ifndef LANE_PNGMETA_H
#define LANE_PNGMETA_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Chunks tEXt de un PNG (lib/png_meta.lua): metadata del estandar
 * de thumbnails (Thumb::URI, Thumb::MTime, Software). Fail-soft:
 * un PNG corrupto devuelve NULL, jamas crash. */

typedef struct {
    char key[80];
    char *value;
} lane_png_text;

typedef struct {
    lane_png_text *items;
    int n;
} lane_png_meta;

/* Lee todos los tEXt de un PNG. NULL si no es un PNG legible. */
lane_png_meta *lane_png_meta_read(const char *path);
void lane_png_meta_free(lane_png_meta *m);
const char *lane_png_meta_get(const lane_png_meta *m, const char *key);

/* Reescribe el PNG insertando los n items como chunks tEXt justo
 * despues de IHDR (los tEXt previos con las mismas claves se
 * eliminan). 0 = ok, -1 = fallo. */
int lane_png_meta_write(const char *path, const lane_png_text *items,
                        int n);

#ifdef __cplusplus
}
#endif

#endif
