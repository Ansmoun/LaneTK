#ifndef LANE_TEXTPOPUP_H
#define LANE_TEXTPOPUP_H

#include "lane/draw.h"
#include "lane/server.h"
#include "lane/widget.h"
#include "lane/window.h"

#ifdef __cplusplus
extern "C" {
#endif

/* TextPopup: ventana flotante one-shot con titulo, KV de metadata y
 * un cuerpo de texto scrolleable (o un widget arbitrario). Se cierra
 * con click fuera (interceptor en las demas ventanas del server) o
 * con el boton "×" del header. Al estilo del widget Lua
 * lib/widgets/textpopup.lua. Esc NO cierra (se consume todo para que
 * no caiga en la cadena global de la app). */

typedef struct lane_textpopup lane_textpopup;

typedef void (*lane_textpopup_close_fn)(lane_textpopup *tp, void *ud);
typedef void (*lane_textpopup_action_fn)(lane_textpopup *tp, void *ud);

typedef struct {
    const char *label;
    lane_textpopup_action_fn fn;
    void *ud;
} lane_textpopup_action;

typedef struct {
    const char *title;      /* default "Detalle" */
    int width;              /* default 720 */
    int height;             /* default 480 */
    int has_pos;            /* 1 = usar x/y tal cual */
    int x, y;
    lane_color bg, fg, muted, accent, separator, urgent;
    const char *const *meta_keys;  /* pares KV opcionales */
    const char *const *meta_vals;
    int nmeta;
    const char *body;       /* texto scrolleable (alternativa a content) */
    lane_widget *content;   /* widget arbitrario */
    double content_h;       /* alto del content para el ScrollView */
    const lane_textpopup_action *actions;
    int nactions;
    lane_textpopup_close_fn on_close;
    void *ud;
} lane_textpopup_opts;

lane_textpopup *lane_textpopup_show(lane_server *s,
                                    const lane_textpopup_opts *opts);
void lane_textpopup_close(lane_textpopup *tp);
int lane_textpopup_visible(const lane_textpopup *tp);
lane_win *lane_textpopup_window(const lane_textpopup *tp);

/* Envuelve una linea en pedazos que caben en max_w (greedy con
 * busqueda binaria sobre pango). Necesita un lane_draw valido para
 * medir (puede ser un image-draw temporal). Devuelve un array de
 * strings a liberar con free() (y el array tambien). */
char **lane_textpopup_wrap_line(lane_draw *d, const char *text, double max_w,
                                const char *font, int *nout);

#ifdef __cplusplus
}
#endif

#endif
