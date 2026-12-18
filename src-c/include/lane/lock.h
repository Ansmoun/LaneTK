#ifndef LANE_LOCK_H
#define LANE_LOCK_H

#include "lane/server.h"
#include "lane/window.h"

/* lane/lock — bloqueo de pantalla (B4).
 *
 * Overlay fullscreen override-redirect: fondo oscurecido, caja central
 * con usuario, entrada de password enmascarada (lane_entry) y mensaje
 * de error. La verificación es un callback (PAM/greetd vive fuera, p.
 * ej. el binario lane-lock de Lane c reutilizando el patrón de Lefty).
 * ESC borra; Enter verifica; éxito → on_unlock + overlay destruido.
 */

typedef struct lane_lock lane_lock;

typedef int (*lane_lock_verify_fn)(const char *user, const char *pass,
                                   void *ud);
typedef void (*lane_lock_unlock_fn)(lane_lock *l, void *ud);

typedef struct {
    const char *user;      /* NULL → uid del proceso (getpwuid) */
    const char *font;      /* NULL → "DejaVu Sans 11" */
    const char *hint;      /* NULL → "Introduce la contraseña" */
    lane_color bg, fg, muted, accent, error;
    lane_lock_verify_fn verify;
    void *verify_ud;
    lane_lock_unlock_fn on_unlock;
    void *ud;
} lane_lock_cfg;

lane_lock *lane_lock_show(lane_server *s, const lane_lock_cfg *cfg);
int lane_lock_visible(const lane_lock *l);
int lane_lock_attempts(const lane_lock *l);
lane_win *lane_lock_window(const lane_lock *l);
void lane_lock_key(lane_lock *l, uint32_t keysym, const char *text);
void lane_lock_free(lane_lock *l);

#endif
