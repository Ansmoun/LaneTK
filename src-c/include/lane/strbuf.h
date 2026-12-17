#ifndef LANE_STRBUF_H
#define LANE_STRBUF_H

#include <stddef.h>

typedef struct {
    char *s;
    size_t len;
    size_t cap;
} lane_strbuf;

int lane_sb_init(lane_strbuf *b);
void lane_sb_free(lane_strbuf *b);
int lane_sb_add(lane_strbuf *b, const char *s, size_t n);
int lane_sb_addf(lane_strbuf *b, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
const char *lane_sb_cstr(lane_strbuf *b);
void lane_sb_reset(lane_strbuf *b);

#endif
