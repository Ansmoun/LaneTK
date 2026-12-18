#ifndef LANE_POWER_H
#define LANE_POWER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Modos de energia (lib/power.lua).
 *
 * Desviacion del Lua congelado: el config ya no es codigo Lua
 * (parsearlo en C exigiria un interprete); es un keyfile propio en
 * ~/.config/lane/power-modes.conf. lane-control escribe esta API,
 * no el archivo, asi que el formato es detalle interno. El helper
 * root sigue siendo /usr/local/bin/lane-power-apply. */

typedef struct {
    char *id;
    char *name;
    char *description;
    char *governor;      /* schedutil | performance | powersave */
    int min_perf_pct;    /* -1 = sin setear */
    int max_perf_pct;
    int no_turbo;        /* -1 = sin setear, 0/1 */
    char *script;        /* opcional, o NULL */
} lane_power_mode;

typedef struct {
    lane_power_mode *modes;
    int n;
    char *active;
} lane_power_cfg;

typedef struct {
    char governor[64];
    int min_perf_pct;    /* -1 = no disponible */
    int max_perf_pct;
    int no_turbo;
} lane_power_state;

/* Ruta del config (LANE_POWER_CONFIG override > ~/.config/lane/). */
void lane_power_config_path(char *out, size_t outsz);

/* Lee el config; si no existe crea el default. Fail-soft: config
 * corrupto = defaults. Devuelve NULL solo si fallo malloc. */
lane_power_cfg *lane_power_load(void);
int lane_power_save(const lane_power_cfg *cfg);
void lane_power_free(lane_power_cfg *cfg);
const lane_power_mode *lane_power_find(const lane_power_cfg *cfg,
                                       const char *id);

/* Estado actual del sistema leido de /sys. */
void lane_power_detect(lane_power_state *out);

/* Aplica un modo. Con pw != NULL: sudo -S -v primero (valida) y
 * luego sudo -n. Con pw == NULL: sudo -n directo (asume cache).
 * out recibe la salida del helper. 0 = ok. */
int lane_power_apply(const lane_power_cfg *cfg, const char *id,
                     const char *pw, char *out, size_t outsz);

/* 1 si /usr/local/bin/lane-power-apply existe. */
int lane_power_helper_installed(void);

#ifdef __cplusplus
}
#endif

#endif
