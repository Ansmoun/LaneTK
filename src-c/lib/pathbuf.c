#include "lane/pathbuf.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *lane_pb_set(lane_pathbuf *p, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(p->buf, sizeof p->buf, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof p->buf) {
        p->buf[0] = '\0';
        p->len = 0;
        return NULL;
    }
    p->len = (size_t)n;
    return p->buf;
}

const char *lane_pb_join(lane_pathbuf *p, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(p->buf + p->len, sizeof p->buf - p->len, fmt, ap);
    va_end(ap);
    if (n < 0 || p->len + (size_t)n >= sizeof p->buf) {
        p->buf[0] = '\0';
        p->len = 0;
        return NULL;
    }
    p->len += (size_t)n;
    return p->buf;
}

const char *lane_pb_home(lane_pathbuf *p, const char *rel)
{
    const char *home = getenv("HOME");
    if (!home || !*home) home = "/tmp";
    p->len = 0;
    return lane_pb_join(p, "%s/%s", home, rel);
}

const char *lane_pb_cstr(const lane_pathbuf *p)
{
    return p->buf;
}
