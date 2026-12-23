#ifndef LANE_ANIM_H
#define LANE_ANIM_H

#include <cairo/cairo.h>
#include "lane/server.h"
#include "lane/widget.h"
#include "lane/window.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Motor de animaciones, al estilo de lib/anim.lua: pool de anims
 * activas con un timer global que solo corre mientras hay anims
 * (coste cero en reposo). Gate opcional: si el caller registro un
 * gate y este devuelve 0 para un efecto, la primitiva aplica el
 * estado final sincronico sin timer y llama a on_done. */

typedef enum {
    LANE_EASE_LINEAR = 0,
    LANE_EASE_IN_QUAD,
    LANE_EASE_OUT_QUAD,
    LANE_EASE_IN_OUT_QUAD,
    LANE_EASE_IN_CUBIC,
    LANE_EASE_OUT_CUBIC,
    LANE_EASE_IN_OUT_CUBIC,
    LANE_EASE_IN_QUART,
    LANE_EASE_OUT_QUART,
    LANE_EASE_IN_OUT_QUART,
    LANE_EASE_IN_EXPO,
    LANE_EASE_OUT_EXPO,
    LANE_EASE_IN_OUT_EXPO,
    LANE_EASE_OUT_BACK,
    LANE_EASE_IN_BACK,
    LANE_EASE_OUT_ELASTIC,
    LANE_EASE_OUT_BOUNCE
} lane_ease_kind;

typedef struct lane_anim lane_anim;

typedef void (*lane_anim_apply_fn)(double eased, double raw, void *ud);
typedef void (*lane_anim_done_fn)(void *ud);
typedef int (*lane_anim_gate_fn)(const char *effect, void *ud);

/* FPS default 30. srv puede ser NULL (modo manual con
 * lane_anim_pump); con srv el tick va por timer del server. */
void lane_anim_init(lane_server *s, int fps);
void lane_anim_set_gate(lane_anim_gate_fn gate, void *ud);
int lane_anim_count(void);
int lane_anim_is_ready(void);
int lane_anim_fps(void);
void lane_anim_set_fps(int fps);

double lane_ease(lane_ease_kind k, double t);

/* apply recibe (eased, raw_t). Si apply escribe en un widget, el
 * caller hace su damage dentro de apply. */
lane_anim *lane_anim_tween(double from, double to, int duration_ms,
                           lane_ease_kind easing, lane_anim_apply_fn apply,
                           void *apply_ud, lane_anim_done_fn on_done,
                           void *done_ud);

typedef void (*lane_anim_color_fn)(lane_color color, void *ud);
lane_anim *lane_anim_tween_rgb(lane_color from, lane_color to,
                               int duration_ms, lane_ease_kind easing,
                               lane_anim_color_fn apply, void *apply_ud,
                               lane_anim_done_fn on_done, void *done_ud);

/* Como tween pero apply decide todo (eased, raw). */
lane_anim *lane_anim_custom(int duration_ms, lane_ease_kind easing,
                            lane_anim_apply_fn apply, void *apply_ud,
                            lane_anim_done_fn on_done, void *done_ud);

/* Muelle fisico: apply recibe (pos, pos). Cancela al asentarse. */
typedef struct {
    double tension;   /* default 200 */
    double friction;  /* default 20 */
    double velocity;  /* default 0 */
} lane_spring_opts;

lane_anim *lane_anim_spring(double from, double target,
                            const lane_spring_opts *opts,
                            lane_anim_apply_fn apply, void *apply_ud,
                            lane_anim_done_fn on_done, void *done_ud);

/* Llama a on_done tras ms. */
lane_anim *lane_anim_delay(int ms, lane_anim_done_fn on_done, void *ud);

/* Repite from->to (LANE_ANIM_LOOP_REPEAT) o ping-pong. on_cycle se
 * llama al terminar cada ciclo (con la fase 1/2). */
typedef enum {
    LANE_ANIM_LOOP_REPEAT = 0,
    LANE_ANIM_LOOP_PING_PONG
} lane_loop_mode;

lane_anim *lane_anim_loop(double from, double to, int duration_ms,
                          lane_ease_kind easing, lane_loop_mode mode,
                          lane_anim_apply_fn apply, void *apply_ud,
                          lane_anim_done_fn on_cycle, void *cycle_ud);

/* Steps encadenados (el siguiente arranca al terminar el anterior). */
typedef enum {
    LANE_STEP_TWEEN = 0,
    LANE_STEP_CUSTOM,
    LANE_STEP_SPRING,
    LANE_STEP_DELAY,
    LANE_STEP_FN
} lane_step_kind;

typedef struct {
    lane_step_kind kind;
    double from, to;
    int duration_ms;
    lane_ease_kind easing;
    lane_spring_opts spring;
    lane_anim_apply_fn apply;
    void *apply_ud;
    lane_anim_done_fn fn;
    void *fn_ud;
} lane_anim_step;

lane_anim *lane_anim_sequence(const lane_anim_step *steps, int nsteps,
                              lane_anim_done_fn on_done, void *ud);

/* n tweens escalonados: el i-esimo arranca tras i*stagger_ms. apply
 * recibe (eased, i) con raw = indice. */
lane_anim *lane_anim_stagger(int n, const double *from, const double *to,
                             int duration_ms, int stagger_ms,
                             lane_ease_kind easing, lane_anim_apply_fn apply,
                             void *apply_ud, lane_anim_done_fn on_done,
                             void *done_ud);

void lane_anim_cancel(lane_anim *a);
void lane_anim_stop_all(void);

/* Avanza un frame manualmente (para tests y modo sin server). */
void lane_anim_pump(long long now_ms);

/* Captura el arbol de un area en una superficie ARGB32. */
cairo_surface_t *lane_anim_snapshot(lane_widget *area, int w, int h);

typedef void (*lane_anim_swap_fn)(void *ud);
typedef struct {
    lane_ease_kind easing;
    double extra_x0, extra_y0, extra_x1, extra_y1;
    lane_anim_done_fn on_done;
    void *ud;
} lane_anim_crossfade_opts;

lane_anim *lane_anim_crossfade(lane_win *window, lane_widget *old_area,
                               lane_anim_swap_fn swap, void *swap_ud,
                               int duration_ms,
                               const lane_anim_crossfade_opts *opts);

#ifdef __cplusplus
}
#endif

#endif
