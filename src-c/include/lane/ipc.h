#ifndef LANE_IPC_H
#define LANE_IPC_H

#include <stddef.h>

#define LANE_IPC_MAX (1u << 20)

int lane_ipc_listen(const char *path);
int lane_ipc_accept(int server_fd);
int lane_ipc_connect(const char *path, int timeout_ms);
int lane_ipc_send(int fd, const void *buf, size_t n, int timeout_ms);
int lane_ipc_recv(int fd, void *buf, size_t cap, size_t *out_n, int timeout_ms);
void lane_ipc_close(int fd);

#endif
