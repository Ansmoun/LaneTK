#include "lane/arena.h"

#include <stdlib.h>
#include <string.h>

struct lane_chunk {
    struct lane_chunk *next;
    size_t cap;
    size_t used;
    size_t pad;
    unsigned char data[];
};

struct lane_arena {
    struct lane_chunk *head;
    size_t default_cap;
};

lane_arena *lane_arena_new(size_t capacity)
{
    if (capacity < 4096) capacity = 4096;
    lane_arena *a = malloc(sizeof *a);
    if (!a) return NULL;
    a->head = malloc(sizeof(struct lane_chunk) + capacity);
    if (!a->head) {
        free(a);
        return NULL;
    }
    a->head->next = NULL;
    a->head->cap = capacity;
    a->head->used = 0;
    a->default_cap = capacity;
    return a;
}

void *lane_arena_alloc(lane_arena *a, size_t n)
{
    if (!a) return NULL;
    n = (n + 15u) & ~(size_t)15u;
    if (n == 0) n = 16;

    struct lane_chunk *c = a->head;
    if (c->cap - c->used < n) {
        size_t cap = a->default_cap > n ? a->default_cap : n;
        struct lane_chunk *nc = malloc(sizeof *nc + cap);
        if (!nc) return NULL;
        nc->next = a->head;
        nc->cap = cap;
        nc->used = 0;
        a->head = nc;
        c = nc;
    }
    void *p = c->data + c->used;
    c->used += n;
    return p;
}

void *lane_arena_alloc0(lane_arena *a, size_t n)
{
    void *p = lane_arena_alloc(a, n);
    if (p) memset(p, 0, n);
    return p;
}

void lane_arena_reset(lane_arena *a)
{
    if (!a || !a->head) return;
    while (a->head->next) {
        struct lane_chunk *c = a->head;
        a->head = c->next;
        free(c);
    }
    a->head->used = 0;
}

void lane_arena_free(lane_arena *a)
{
    if (!a) return;
    struct lane_chunk *c = a->head;
    while (c) {
        struct lane_chunk *nx = c->next;
        free(c);
        c = nx;
    }
    free(a);
}

size_t lane_arena_used(const lane_arena *a)
{
    if (!a) return 0;
    size_t u = 0;
    for (const struct lane_chunk *c = a->head; c; c = c->next) u += c->used;
    return u;
}
