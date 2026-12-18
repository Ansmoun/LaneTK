#ifndef LANE_INTRO_H
#define LANE_INTRO_H

#include "lane/widget.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Intro: animaciones de entrada para widgets animables
 * (widgets/intro.lua). Recorre el arbol recursivamente y, para cada
 * widget con anim_kind, resetea o dispara la animacion.
 *
 * Tipos soportados hoy en C:
 *   DUALSPARK  -> alpha/reveal (si ya tiene >= 2 muestras)
 *   BARROW     -> stagger por fila sobre rows[i].reveal
 *   KV         -> alpha sobre lane_kv (set_alpha)
 * RING y SPARK quedan reservados hasta portar esos widgets.
 *
 * Gate global: lane_intro_set_enabled(0) hace reset/play no-op
 * (equivalente a animate_widgets = false del config Lua). */

void lane_intro_set_enabled(int enabled);
int lane_intro_enabled(void);

/* Cancela los tweens de intro del arbol (llamar al cambiar de tab
 * antes del reset+play del tab nuevo). */
void lane_intro_cancel(lane_widget *root);

/* Pone los campos de animacion a su estado inicial. */
void lane_intro_reset(lane_widget *root);

/* Dispara las animaciones de entrada. */
void lane_intro_play(lane_widget *root);

#ifdef __cplusplus
}
#endif

#endif
