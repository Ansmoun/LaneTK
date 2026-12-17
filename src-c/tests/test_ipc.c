#include "lane/ipc.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d) errno=%s\n", #cond, __FILE__, __LINE__, errno ? strerror(errno) : "-"); n_fail++; } } while (0)

static char g_path[128];

static void make_path(void)
{
    snprintf(g_path, sizeof g_path, "/tmp/lane-test-ipc-%d.sock", (int)getpid());
}

int main(void)
{
    make_path();

    int srv = lane_ipc_listen(g_path);
    CHECK(srv >= 0);

    int cli = lane_ipc_connect(g_path, 1000);
    CHECK(cli >= 0);

    int conn = lane_ipc_accept(srv);
    CHECK(conn >= 0);

    const char *msg = "hola ipc lane";
    CHECK(lane_ipc_send(cli, msg, strlen(msg), 1000) == 0);

    char buf[256];
    size_t n = 0;
    CHECK(lane_ipc_recv(conn, buf, sizeof buf, &n, 1000) == 0);
    CHECK(n == strlen(msg));
    CHECK(memcmp(buf, msg, n) == 0);

    const char *reply = "eco";
    CHECK(lane_ipc_send(conn, reply, 3, 1000) == 0);
    CHECK(lane_ipc_recv(cli, buf, sizeof buf, &n, 1000) == 0);
    CHECK(n == 3 && memcmp(buf, "eco", 3) == 0);

    errno = 0;
    CHECK(lane_ipc_recv(conn, buf, sizeof buf, &n, 60) == -1);
    CHECK(errno == ETIMEDOUT);

    void *toobig = malloc(LANE_IPC_MAX + 1);
    CHECK(toobig != NULL);
    CHECK(lane_ipc_send(cli, toobig, LANE_IPC_MAX + 1, 10) == -1);
    free(toobig);

    int pass = 0;
    for (int i = 0; i < 20; i++) {
        char small[32];
        int len = snprintf(small, sizeof small, "msg-%d", i);
        if (lane_ipc_send(cli, small, (size_t)len, 100) == 0) pass++;
    }
    CHECK(pass == 20);
    int got = 0;
    for (int i = 0; i < 20; i++) {
        size_t rn = 0;
        if (lane_ipc_recv(conn, buf, sizeof buf, &rn, 100) == 0) {
            got++;
            CHECK(rn > 0 && rn < sizeof buf);
        }
    }
    CHECK(got == 20);

    lane_ipc_close(cli);
    lane_ipc_close(conn);

    CHECK(lane_ipc_connect(g_path, 1000) >= 0);
    CHECK(lane_ipc_accept(srv) >= 0);

    lane_ipc_close(srv);
    unlink(g_path);

    if (n_fail) {
        fprintf(stderr, "test_ipc: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_ipc: TODO OK\n");
    return 0;
}
