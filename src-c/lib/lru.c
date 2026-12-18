#include "lane/lru.h"

#include <stdlib.h>
#include <string.h>

#define LRU_BUCKETS 256

typedef struct lru_node {
    char *key;
    void *value;
    long long bytes;
    struct lru_node *prev, *next;
    struct lru_node *hnext;
} lru_node;

struct lane_lru {
    int max_items;
    long long budget_bytes;
    long long bytes;
    int count;
    long long evictions, hits, misses;
    lru_node *head, *tail;
    lru_node *buckets[LRU_BUCKETS];
    lane_lru_evict_fn evict;
    void *ud;
};

static unsigned lru_hash(const char *s)
{
    unsigned h = 5381;
    while (*s) h = h * 33u + (unsigned char)*s++;
    return h & (LRU_BUCKETS - 1);
}

lane_lru *lane_lru_new(int max_items, long long budget_bytes,
                       lane_lru_evict_fn evict, void *ud)
{
    lane_lru *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->max_items = max_items > 0 ? max_items : 1000;
    c->budget_bytes = budget_bytes;
    c->evict = evict;
    c->ud = ud;
    return c;
}

static void unlink_node(lane_lru *c, lru_node *n)
{
    if (n->prev) n->prev->next = n->next;
    else c->head = n->next;
    if (n->next) n->next->prev = n->prev;
    else c->tail = n->prev;
    n->prev = n->next = NULL;
}

static void push_front(lane_lru *c, lru_node *n)
{
    n->prev = NULL;
    n->next = c->head;
    if (c->head) c->head->prev = n;
    c->head = n;
    if (!c->tail) c->tail = n;
}

static void evict_node(lane_lru *c, lru_node *n)
{
    unlink_node(c, n);
    unsigned b = lru_hash(n->key);
    lru_node **pp = &c->buckets[b];
    while (*pp && *pp != n) pp = &(*pp)->hnext;
    if (*pp) *pp = n->hnext;
    c->count--;
    c->bytes -= n->bytes;
    c->evictions++;
    if (c->evict) c->evict(n->key, n->value, c->ud);
    free(n->key);
    free(n);
}

void *lane_lru_get(lane_lru *c, const char *key, int *found)
{
    if (found) *found = 0;
    if (!c || !key) return NULL;
    lru_node *n = c->buckets[lru_hash(key)];
    while (n && strcmp(n->key, key) != 0) n = n->hnext;
    if (!n) {
        c->misses++;
        return NULL;
    }
    unlink_node(c, n);
    push_front(c, n);
    c->hits++;
    if (found) *found = 1;
    return n->value;
}

static void evict_until_fits(lane_lru *c, long long incoming)
{
    while (c->count >= c->max_items && c->tail) {
        evict_node(c, c->tail);
    }
    if (c->budget_bytes > 0) {
        while (c->tail && c->bytes + incoming > c->budget_bytes) {
            evict_node(c, c->tail);
        }
    }
}

void lane_lru_put(lane_lru *c, const char *key, void *value,
                  long long bytes)
{
    if (!c || !key) return;
    unsigned b = lru_hash(key);
    lru_node *n = c->buckets[b];
    while (n && strcmp(n->key, key) != 0) n = n->hnext;
    if (n) {
        n->value = value;
        c->bytes -= n->bytes;
        n->bytes = bytes > 0 ? bytes : 0;
        c->bytes += n->bytes;
        unlink_node(c, n);
        push_front(c, n);
        return;
    }
    evict_until_fits(c, bytes > 0 ? bytes : 0);
    n = calloc(1, sizeof *n);
    if (!n) return;
    n->key = strdup(key);
    if (!n->key) {
        free(n);
        return;
    }
    n->value = value;
    n->bytes = bytes > 0 ? bytes : 0;
    n->hnext = c->buckets[b];
    c->buckets[b] = n;
    push_front(c, n);
    c->count++;
    c->bytes += n->bytes;
}

int lane_lru_len(const lane_lru *c)
{
    return c ? c->count : 0;
}

void lane_lru_remove(lane_lru *c, const char *key)
{
    if (!c || !key) return;
    unsigned b = lru_hash(key);
    lru_node **pp = &c->buckets[b];
    while (*pp && strcmp((*pp)->key, key) != 0) pp = &(*pp)->hnext;
    if (*pp) evict_node(c, *pp);
}

void lane_lru_clear(lane_lru *c)
{
    if (!c) return;
    while (c->tail) evict_node(c, c->tail);
}

void lane_lru_free(lane_lru *c)
{
    if (!c) return;
    lane_lru_clear(c);
    free(c);
}

void lane_lru_get_stats(const lane_lru *c, lane_lru_stats *out)
{
    if (!out) return;
    if (!c) {
        memset(out, 0, sizeof *out);
        return;
    }
    out->items = c->count;
    out->bytes = c->bytes;
    out->evictions = c->evictions;
    out->hits = c->hits;
    out->misses = c->misses;
}
