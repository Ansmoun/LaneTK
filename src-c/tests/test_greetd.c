#include "lane/greetd.h"

#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static int checks;
static int failures;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { \
        failures++; \
        fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
    } \
} while (0)

typedef struct {
    int listen_fd;
    int failed;
    const char *long_error;
} fake_server;

static void server_fail(fake_server *server, int line, const char *expr)
{
    if (!server->failed)
        fprintf(stderr, "servidor FALLA linea %d: %s\n", line, expr);
    server->failed = 1;
}

#define SERVER_RUN(server, expr) do { \
    if ((expr) != 0) { \
        server_fail((server), __LINE__, #expr); \
        goto fail; \
    } \
} while (0)

static int wait_fd(int fd, short events)
{
    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = events;
    pfd.revents = 0;
    int rc;
    do {
        rc = poll(&pfd, 1, 5000);
    } while (rc < 0 && errno == EINTR);
    if (rc != 1) return -1;
    if (pfd.revents & (events | POLLHUP | POLLERR)) return 0;
    return -1;
}

static int server_accept(int fd)
{
    if (wait_fd(fd, POLLIN) != 0) return -1;
    int conn;
    do {
        conn = accept(fd, NULL, NULL);
    } while (conn < 0 && errno == EINTR);
    return conn;
}

static int server_read_full(int fd, void *buf, size_t n)
{
    size_t got = 0;
    while (got < n) {
        if (wait_fd(fd, POLLIN) != 0) return -1;
        ssize_t r = recv(fd, (char *)buf + got, n - got, 0);
        if (r == 0) return -1;
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        got += (size_t)r;
    }
    return 0;
}

static int server_write_full(int fd, const void *buf, size_t n)
{
    size_t put = 0;
    while (put < n) {
        if (wait_fd(fd, POLLOUT) != 0) return -1;
        ssize_t w = send(fd, (const char *)buf + put, n - put, MSG_NOSIGNAL);
        if (w == 0) return -1;
        if (w < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        put += (size_t)w;
    }
    return 0;
}

static int server_read_frame(int fd, char **out)
{
    uint8_t hdr[4];
    if (server_read_full(fd, hdr, sizeof hdr) != 0) return -1;
    uint32_t len = (uint32_t)hdr[0] | ((uint32_t)hdr[1] << 8) |
                   ((uint32_t)hdr[2] << 16) | ((uint32_t)hdr[3] << 24);
    if (len < 1 || len > 1024 * 1024) return -1;
    char *buf = malloc((size_t)len + 1);
    if (!buf) return -1;
    if (server_read_full(fd, buf, len) != 0) {
        free(buf);
        return -1;
    }
    buf[len] = '\0';
    *out = buf;
    return 0;
}

static lane_json *server_read_json(int fd)
{
    char *json = NULL;
    if (server_read_frame(fd, &json) != 0) return NULL;
    lane_json *msg = lane_json_parse(json);
    free(json);
    return msg;
}

static int server_send_frame(int fd, const char *json, int fragmented)
{
    size_t len = strlen(json);
    if (len < 1 || len > 1024 * 1024) return -1;
    uint8_t hdr[4] = {
        (uint8_t)(len & 0xff),
        (uint8_t)((len >> 8) & 0xff),
        (uint8_t)((len >> 16) & 0xff),
        (uint8_t)((len >> 24) & 0xff)
    };
    if (fragmented) {
        for (size_t i = 0; i < sizeof hdr; i++)
            if (server_write_full(fd, hdr + i, 1) != 0) return -1;
        for (size_t i = 0; i < len; i++)
            if (server_write_full(fd, json + i, 1) != 0) return -1;
        return 0;
    }
    if (server_write_full(fd, hdr, sizeof hdr) != 0) return -1;
    return server_write_full(fd, json, len);
}

static int server_expect_message(int fd, const char *type, const char *key,
                                 const char *value, int null_value)
{
    lane_json *msg = server_read_json(fd);
    if (!msg) return -1;
    const char *got_type = lane_json_str(lane_json_get(msg, "type"));
    int rc = got_type && strcmp(got_type, type) == 0 ? 0 : -1;
    if (rc == 0 && key) {
        const lane_json *v = lane_json_get(msg, key);
        if (null_value) {
            rc = v && v->type == LANE_JSON_NULL ? 0 : -1;
        } else {
            const char *got = lane_json_str(v);
            rc = got && value && strcmp(got, value) == 0 ? 0 : -1;
        }
    }
    lane_json_free(msg);
    return rc;
}

static int server_expect_start(int fd)
{
    lane_json *msg = server_read_json(fd);
    if (!msg) return -1;
    const char *type = lane_json_str(lane_json_get(msg, "type"));
    const lane_json *cmd = lane_json_get(msg, "cmd");
    int rc = type && strcmp(type, "start_session") == 0 &&
             lane_json_len(cmd) == 3 ? 0 : -1;
    if (rc == 0) {
        const char *values[] = { "bspwm", "-c", "lane" };
        for (int i = 0; i < 3; i++) {
            const char *got = lane_json_str(lane_json_at(cmd, i));
            if (!got || strcmp(got, values[i]) != 0) rc = -1;
        }
    }
    lane_json_free(msg);
    return rc;
}

static int server_expect_eof(int fd)
{
    if (wait_fd(fd, POLLIN) != 0) return -1;
    char byte;
    ssize_t n = recv(fd, &byte, 1, 0);
    return n == 0 ? 0 : -1;
}

static void *server_main(void *arg)
{
    fake_server *server = arg;
    int conn = -1;

    conn = server_accept(server->listen_fd);
    SERVER_RUN(server, conn < 0);
    SERVER_RUN(server, server_expect_message(conn, "create_session",
                                              "username", "alice", 0));
    SERVER_RUN(server, server_send_frame(conn,
        "{\"type\":\"auth_message\",\"auth_message_type\":\"secret\",\"auth_message\":\"Password:\"}", 1));
    SERVER_RUN(server, server_expect_message(conn,
        "post_auth_message_response", "response", "s3cr3t", 0));
    SERVER_RUN(server, server_send_frame(conn, "{\"type\":\"success\"}", 0));
    SERVER_RUN(server, server_expect_start(conn));
    SERVER_RUN(server, server_expect_eof(conn));
    close(conn);
    conn = -1;

    conn = server_accept(server->listen_fd);
    SERVER_RUN(server, conn < 0);
    SERVER_RUN(server, server_expect_message(conn, "create_session",
                                              "username", "bob", 0));
    SERVER_RUN(server, server_send_frame(conn,
        "{\"type\":\"auth_message\",\"auth_message_type\":\"info\",\"auth_message\":\"Continue\"}", 0));
    SERVER_RUN(server, server_expect_message(conn,
        "post_auth_message_response", "response", NULL, 1));
    SERVER_RUN(server, server_send_frame(conn, "{\"type\":\"success\"}", 0));
    close(conn);
    conn = -1;

    conn = server_accept(server->listen_fd);
    SERVER_RUN(server, conn < 0);
    SERVER_RUN(server, server_expect_message(conn, "cancel_session", NULL,
                                              NULL, 0));
    close(conn);
    conn = -1;

    conn = server_accept(server->listen_fd);
    SERVER_RUN(server, conn < 0);
    SERVER_RUN(server, server_expect_message(conn, "create_session",
                                              "username", "carol", 0));
    SERVER_RUN(server, server_send_frame(conn, "{roto", 0));
    close(conn);
    conn = -1;

    conn = server_accept(server->listen_fd);
    SERVER_RUN(server, conn < 0);
    SERVER_RUN(server, server_expect_message(conn, "create_session",
                                              "username", "dave", 0));
    SERVER_RUN(server, server_send_frame(conn, server->long_error, 0));
    close(conn);
    conn = -1;

    conn = server_accept(server->listen_fd);
    SERVER_RUN(server, conn < 0);
    SERVER_RUN(server, server_expect_message(conn, "create_session",
                                              "username", "erin", 0));
    SERVER_RUN(server, server_write_full(conn, "\0\0\0\0", 4));
    close(conn);
    conn = -1;

    conn = server_accept(server->listen_fd);
    SERVER_RUN(server, conn < 0);
    SERVER_RUN(server, server_expect_message(conn, "create_session",
                                              "username", "frank", 0));
    SERVER_RUN(server, server_send_frame(conn, "{\"type\":\"future\"}", 0));
    close(conn);
    conn = -1;
    return NULL;

fail:
    if (conn >= 0) close(conn);
    server->failed = 1;
    return NULL;
}

static char *make_long_error(size_t len)
{
    const char *prefix =
        "{\"type\":\"error\",\"error_type\":\"auth_error\",\"description\":\"";
    const char *suffix = "\"}";
    char *json = malloc(strlen(prefix) + len + strlen(suffix) + 1);
    if (!json) return NULL;
    strcpy(json, prefix);
    memset(json + strlen(prefix), 'x', len);
    strcpy(json + strlen(prefix) + len, suffix);
    return json;
}

static int make_listener(const char *path)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    if (strlen(path) >= sizeof addr.sun_path) {
        close(fd);
        return -1;
    }
    strcpy(addr.sun_path, path);
    if (bind(fd, (struct sockaddr *)&addr, sizeof addr) != 0 ||
        listen(fd, 8) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    char path[108];
    snprintf(path, sizeof path, "/tmp/lane-test-greetd-%d.sock", (int)getpid());
    unlink(path);

    unsetenv("GREETD_SOCK");
    CHECK(lane_greetd_connect(NULL) == NULL);
    CHECK(lane_greetd_connect("/tmp/this-socket-path-is-deliberately-too-long-for-sockaddr-un") == NULL);

    char *long_error = make_long_error(1200);
    CHECK(long_error != NULL);
    if (!long_error) return 1;

    int listener = make_listener(path);
    CHECK(listener >= 0);
    if (listener < 0) {
        free(long_error);
        return 1;
    }
    fake_server server = { .listen_fd = listener, .failed = 0,
                           .long_error = long_error };
    pthread_t thread;
    CHECK(pthread_create(&thread, NULL, server_main, &server) == 0);

    setenv("GREETD_SOCK", path, 1);
    lane_greetd_client *client = lane_greetd_connect(NULL);
    CHECK(client != NULL);
    lane_greetd_response response = {0};

    if (client) {
        CHECK(lane_greetd_create_session(client, "alice", &response) == 0);
        CHECK(response.kind == LANE_GREETD_AUTH_MESSAGE);
        CHECK(response.auth_message_type &&
              strcmp(response.auth_message_type, "secret") == 0);
        CHECK(response.auth_message &&
              strcmp(response.auth_message, "Password:") == 0);
        CHECK(response.raw != NULL);
        lane_greetd_response_free(&response);
        CHECK(response.raw == NULL && response.auth_message == NULL);

        CHECK(lane_greetd_post_auth_response(client, "s3cr3t", &response) == 0);
        CHECK(response.kind == LANE_GREETD_SUCCESS);
        lane_greetd_response_free(&response);

        const char *argv[] = { "bspwm", "-c", "lane" };
        CHECK(lane_greetd_start_session(client, argv, 3) == 0);
        lane_greetd_close(client);
    }

    client = lane_greetd_connect(path);
    CHECK(client != NULL);
    if (client) {
        CHECK(lane_greetd_create_session(client, "bob", &response) == 0);
        CHECK(response.kind == LANE_GREETD_AUTH_MESSAGE);
        lane_greetd_response_free(&response);
        CHECK(lane_greetd_post_auth_response(client, NULL, &response) == 0);
        CHECK(response.kind == LANE_GREETD_SUCCESS);
        lane_greetd_response_free(&response);
        lane_greetd_close(client);
    }

    client = lane_greetd_connect(path);
    CHECK(client != NULL);
    if (client) {
        CHECK(lane_greetd_cancel_session(client) == 0);
        lane_greetd_close(client);
    }

    client = lane_greetd_connect(path);
    CHECK(client != NULL);
    if (client) {
        CHECK(lane_greetd_create_session(client, "carol", &response) == 0);
        CHECK(response.kind == LANE_GREETD_PARSE_ERROR);
        CHECK(response.description &&
              strcmp(response.description, "Respuesta JSON invalida") == 0);
        CHECK(response.raw == NULL);
        lane_greetd_response_free(&response);
        lane_greetd_close(client);
    }

    client = lane_greetd_connect(path);
    CHECK(client != NULL);
    if (client) {
        CHECK(lane_greetd_create_session(client, "dave", &response) == 0);
        CHECK(response.kind == LANE_GREETD_ERROR);
        CHECK(response.error_type &&
              strcmp(response.error_type, "auth_error") == 0);
        CHECK(response.description != NULL);
        CHECK(response.description && strlen(response.description) == 1200);
        CHECK(response.description &&
              strspn(response.description, "x") == 1200);
        lane_greetd_response_free(&response);
        lane_greetd_close(client);
    }

    client = lane_greetd_connect(path);
    CHECK(client != NULL);
    if (client) {
        CHECK(lane_greetd_create_session(client, "erin", &response) == -1);
        CHECK(response.kind == LANE_GREETD_IO_ERROR);
        lane_greetd_response_free(&response);
        lane_greetd_close(client);
    }

    client = lane_greetd_connect(path);
    CHECK(client != NULL);
    if (client) {
        CHECK(lane_greetd_create_session(client, "frank", &response) == 0);
        CHECK(response.kind == LANE_GREETD_UNKNOWN);
        lane_greetd_response_free(&response);
        lane_greetd_close(client);
    }

    CHECK(pthread_join(thread, NULL) == 0);
    CHECK(server.failed == 0);
    close(listener);
    unlink(path);
    unsetenv("GREETD_SOCK");
    free(long_error);

    if (failures) {
        fprintf(stderr, "test_greetd: %d FALLAS\n", failures);
        return 1;
    }
    printf("test_greetd: %d checks OK\n", checks);
    return 0;
}
