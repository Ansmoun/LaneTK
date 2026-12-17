#ifndef LANE_XKB_H
#define LANE_XKB_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Estado xkbcommon con resolucion de layout, al estilo de lib/xkb.lua:
 *   1. nombres pasados explicitamente
 *   2. env XKB_DEFAULT_*
 *   3. setxkbmap -query (layout actual del servidor X11)
 *   4. default de xkbcommon */

typedef struct lane_xkb lane_xkb;

typedef struct {
    const char *rules;
    const char *model;
    const char *layout;
    const char *variant;
    const char *options;
} lane_xkb_names;

typedef struct {
    int shift, lock, ctrl, alt, num, mod3, super, mod5;
} lane_xkb_mods;

#define LANE_KEY_UP 0
#define LANE_KEY_DOWN 1

lane_xkb *lane_xkb_new(const lane_xkb_names *names);
void lane_xkb_free(lane_xkb *x);

void lane_xkb_update_key(lane_xkb *x, uint32_t keycode, int direction);

/* UTF-8 que produce la tecla; "" si no produce texto. Valido hasta el
 * proximo call sobre el mismo estado. */
const char *lane_xkb_key_utf8(lane_xkb *x, uint32_t keycode);
uint32_t lane_xkb_key_sym(lane_xkb *x, uint32_t keycode);
const char *lane_xkb_key_name(lane_xkb *x, uint32_t keycode);
void lane_xkb_decode_mods(unsigned x11_state, lane_xkb_mods *out);

/* keysym desde nombre ("Return", "Escape", "F1"...). */
uint32_t lane_xkb_from_name(const char *name);

/* Query del layout actual via `setxkbmap -query` (popen). Devuelve 0
 * si encontro layout (copiado a out). */
int lane_xkb_query_layout(char *out, unsigned buflen);

#ifdef __cplusplus
}
#endif

#endif
