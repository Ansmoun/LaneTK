#include "lane/strbuf.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int lane_sb_init(lane_strbuf *b)
{
    b->cap = 256;
    b->len = 0;
    b->s = malloc(b->cap);
    if (!b->s) return -1;
    b->s[0] = '\0';
    return 0;
}

void lane_sb_free(lane_strbuf *b)
{
    free(b->s);
    b->s = NULL;
    b->len = 0;
    b->cap = 0;
}

static int lane_sb_reserve(lane_strbuf *b, size_t need)
{
    if (!b->s && lane_sb_init(b)) return -1;
    if (need <= b->cap) return 0;
    size_t cap = b->cap;
    while (cap < need) cap *= 2;
    char *ns = realloc(b->s, cap);
    if (!ns) return -1;
    b->s = ns;
    b->cap = cap;
    return 0;
}

int lane_sb_add(lane_strbuf *b, const char *s, size_t n)
{
    if (lane_sb_reserve(b, b->len + n + 1)) return -1;
    if (n) memcpy(b->s + b->len, s, n);
    b->len += n;
    b->s[b->len] = '\0';
    return 0;
}

int lane_sb_addf(lane_strbuf *b, const char *fmt, ...)
{
    if (!b->s && lane_sb_init(b)) return -1;
    va_list ap;
    va_start(ap, fmt);
    va_list ap2;
    va_copy(ap2, ap);
    int need = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (need < 0) {
        va_end(ap2);
        return -1;
    }
    if (lane_sb_reserve(b, b->len + (size_t)need + 1)) {
        va_end(ap2);
        return -1;
    }
    vsnprintf(b->s + b->len, (size_t)need + 1, fmt, ap2);
    va_end(ap2);
    b->len += (size_t)need;
    return 0;
}

const char *lane_sb_cstr(lane_strbuf *b)
{
    if (!b->s && lane_sb_init(b)) return NULL;
    b->s[b->len] = '\0';
    return b->s;
}

void lane_sb_reset(lane_strbuf *b)
{
    b->len = 0;
    if (b->s) b->s[0] = '\0';
}
