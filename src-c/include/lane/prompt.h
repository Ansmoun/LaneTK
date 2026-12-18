#ifndef LANE_PROMPT_H
#define LANE_PROMPT_H

#include "lane/draw.h"
#include "lane/server.h"
#include "lane/window.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Prompt modal para pedir texto (contrasenas, rutas, nombres), al
 * estilo del widget Lua lib/widgets/prompt.lua: ventana kind=menu
 * override-redirect con titulo, entry (con mascara opcional) y hint.
 * El foco de input se pide a mano porque el WM no se lo da a una
 * ventana override. */

typedef struct lane_prompt lane_prompt;

typedef void (*lane_prompt_submit_fn)(lane_prompt *p, const char *text,
                                      void *ud);
typedef void (*lane_prompt_cancel_fn)(lane_prompt *p, void *ud);

typedef struct {
    const char *title;
    const char *hint;
    int mask;       /* 1 = ocultar caracteres (default) */
    int width;      /* default 400 */
    int height;     /* default 130 */
    lane_prompt_submit_fn on_submit;
    lane_prompt_cancel_fn on_cancel;
    void *ud;
} lane_prompt_opts;

lane_prompt *lane_prompt_new(lane_server *s, lane_win *parent);
void lane_prompt_free(lane_prompt *p);

void lane_prompt_set_colors(lane_prompt *p, lane_color bg, lane_color fg,
                            lane_color muted, lane_color accent,
                            lane_color entry_bg, lane_color entry_border);

void lane_prompt_show(lane_prompt *p, const lane_prompt_opts *opts);

/* Inyecta una tecla (keysym + texto UTF-8) en la entry activa: misma
 * ruta que el dispatch de eventos, útil para automatización y para
 * agentes (polkit) que trasladan input propio. */
void lane_prompt_key(lane_prompt *p, uint32_t keysym, const char *text);
void lane_prompt_close(lane_prompt *p);
int lane_prompt_visible(const lane_prompt *p);
const char *lane_prompt_text(const lane_prompt *p);

#ifdef __cplusplus
}
#endif

#endif
