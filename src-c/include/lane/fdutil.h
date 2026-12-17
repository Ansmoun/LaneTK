#ifndef LANE_FDUTIL_H
#define LANE_FDUTIL_H

#include <stddef.h>
#include <sys/types.h>
#include "lane/strbuf.h"

int lane_fd_cloexec(int fd);
int lane_fd_nonblock(int fd, int on);
ssize_t lane_write_all(int fd, const void *buf, size_t n);
ssize_t lane_read_all(int fd, void *buf, size_t n);
int lane_fd_read_str(int fd, lane_strbuf *out, size_t max);

#endif
