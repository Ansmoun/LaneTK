#ifndef LANE_LRU_H
#define LANE_LRU_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Cache LRU con presupuesto de entradas y de bytes (lib/lru.lua +
 * images.lru_new). Desalojo por entrada (la menos usada) con
 * callback para liberar el recurso. Los valores pueden ser NULL
 * (cache de misses negativos): get distingue "no esta" de "esta". */

typedef struct lane_lru lane_lru;

typedef void (*lane_lru_evict_fn)(const char *key, void *value,
                                  void *ud);

/* max_items <= 0 = 1000; budget_bytes <= 0 = sin limite de bytes. */
lane_lru *lane_lru_new(int max_items, long long budget_bytes,
                       lane_lru_evict_fn evict, void *ud);

/* found != NULL: *found = 1 si la clave esta (valor puede ser
 * NULL), 0 si no. Mover a MRU. */
void *lane_lru_get(lane_lru *c, const char *key, int *found);

/* Inserta o actualiza; desaloja por la cola LRU hasta caber. */
void lane_lru_put(lane_lru *c, const char *key, void *value,
                  long long bytes);
int lane_lru_len(const lane_lru *c);
void lane_lru_remove(lane_lru *c, const char *key);
void lane_lru_clear(lane_lru *c);
void lane_lru_free(lane_lru *c);

typedef struct {
    int items;
    long long bytes;
    long long evictions;
    long long hits;
    long long misses;
} lane_lru_stats;

void lane_lru_get_stats(const lane_lru *c, lane_lru_stats *out);

#ifdef __cplusplus
}
#endif

#endif
