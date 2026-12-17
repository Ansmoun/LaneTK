#ifndef LANE_PATHBUF_H
#define LANE_PATHBUF_H

#include <limits.h>
#include <stddef.h>

typedef struct {
    char buf[PATH_MAX];
    size_t len;
} lane_pathbuf;

const char *lane_pb_set(lane_pathbuf *p, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
const char *lane_pb_join(lane_pathbuf *p, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
const char *lane_pb_home(lane_pathbuf *p, const char *rel);
const char *lane_pb_cstr(const lane_pathbuf *p);

#endif
