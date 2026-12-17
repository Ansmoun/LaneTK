#ifndef LANE_ARENA_H
#define LANE_ARENA_H

#include <stddef.h>

typedef struct lane_arena lane_arena;

lane_arena *lane_arena_new(size_t capacity);
void lane_arena_free(lane_arena *a);
void *lane_arena_alloc(lane_arena *a, size_t n);
void *lane_arena_alloc0(lane_arena *a, size_t n);
void lane_arena_reset(lane_arena *a);
size_t lane_arena_used(const lane_arena *a);

#endif
