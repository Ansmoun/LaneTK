#include "lane/greetd.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define GREETD_MAX_PAYLOAD (1024 * 1024)

struct lane_greetd_client {
    int fd;
    char *sock_path;
};

static int greetd_read_full(int fd, void *buf, size_t n)
{
    size_t got = 0;
    while (got < n) {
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

static int greetd_write_full(int fd, const void *buf, size_t n)
{
    size_t put = 0;
    while (put < n) {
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

static int greetd_send_text(lane_greetd_client *client, const char *json)
{
    if (!client || client->fd < 0 || !json) return -1;
    size_t len = strlen(json);
    if (len < 1 || len > GREETD_MAX_PAYLOAD) return -1;
    uint8_t hdr[4] = {
        (uint8_t)(len & 0xff),
        (uint8_t)((len >> 8) & 0xff),
        (uint8_t)((len >> 16) & 0xff),
        (uint8_t)((len >> 24) & 0xff)
    };
    if (greetd_write_full(client->fd, hdr, sizeof hdr) != 0) return -1;
    return greetd_write_full(client->fd, json, len);
}

static int greetd_send_json(lane_greetd_client *client, const lane_json *msg)
{
    char *json = lane_json_encode(msg);
    if (!json) return -1;
    int rc = greetd_send_text(client, json);
    free(json);
    return rc;
}

static void greetd_response_clear(lane_greetd_response *out)
{
    if (!out) return;
    free(out->auth_message_type);
    free(out->auth_message);
    free(out->error_type);
    free(out->description);
    if (out->raw) lane_json_free(out->raw);
    memset(out, 0, sizeof *out);
    out->kind = LANE_GREETD_IO_ERROR;
}

static int greetd_set_string(char **dst, const char *src)
{
    if (!src) return 0;
    char *copy = strdup(src);
    if (!copy) return -1;
    *dst = copy;
    return 0;
}

static int greetd_recv_response(lane_greetd_client *client,
                                lane_greetd_response *out)
{
    if (!client || client->fd < 0 || !out) return -1;
    memset(out, 0, sizeof *out);
    out->kind = LANE_GREETD_IO_ERROR;

    uint8_t hdr[4];
    if (greetd_read_full(client->fd, hdr, sizeof hdr) != 0) return -1;
    uint32_t len = (uint32_t)hdr[0] | ((uint32_t)hdr[1] << 8) |
                   ((uint32_t)hdr[2] << 16) | ((uint32_t)hdr[3] << 24);
    if (len < 1 || len > GREETD_MAX_PAYLOAD) return -1;
    char *buf = malloc((size_t)len + 1);
    if (!buf) return -1;
    if (greetd_read_full(client->fd, buf, len) != 0) {
        free(buf);
        return -1;
    }
    buf[len] = '\0';

    lane_json *msg = lane_json_parse(buf);
    free(buf);
    if (!msg) {
        out->kind = LANE_GREETD_PARSE_ERROR;
        if (greetd_set_string(&out->description,
                              "Respuesta JSON invalida") != 0) {
            greetd_response_clear(out);
            return -1;
        }
        return 0;
    }
    out->raw = msg;
    const lane_json *type = lane_json_get(msg, "type");
    const char *kind = lane_json_str(type);
    if (kind && strcmp(kind, "auth_message") == 0)
        out->kind = LANE_GREETD_AUTH_MESSAGE;
    else if (kind && strcmp(kind, "success") == 0)
        out->kind = LANE_GREETD_SUCCESS;
    else if (kind && strcmp(kind, "error") == 0)
        out->kind = LANE_GREETD_ERROR;
    else
        out->kind = LANE_GREETD_UNKNOWN;

    const lane_json *v;
    v = lane_json_get(msg, "auth_message_type");
    if (greetd_set_string(&out->auth_message_type, lane_json_str(v)) != 0)
        goto fail;
    v = lane_json_get(msg, "auth_message");
    if (greetd_set_string(&out->auth_message, lane_json_str(v)) != 0)
        goto fail;
    v = lane_json_get(msg, "error_type");
    if (greetd_set_string(&out->error_type, lane_json_str(v)) != 0)
        goto fail;
    v = lane_json_get(msg, "description");
    if (greetd_set_string(&out->description, lane_json_str(v)) != 0)
        goto fail;
    return 0;

fail:
    greetd_response_clear(out);
    return -1;
}

lane_greetd_client *lane_greetd_connect(const char *sock_path)
{
    if (!sock_path || !*sock_path) sock_path = getenv("GREETD_SOCK");
    if (!sock_path || !*sock_path) return NULL;

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return NULL;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    if (strlen(sock_path) >= sizeof addr.sun_path) {
        close(fd);
        return NULL;
    }
    strcpy(addr.sun_path, sock_path);
    if (connect(fd, (struct sockaddr *)&addr, sizeof addr) != 0) {
        close(fd);
        return NULL;
    }

    lane_greetd_client *client = calloc(1, sizeof *client);
    if (!client) {
        close(fd);
        return NULL;
    }
    client->fd = fd;
    client->sock_path = strdup(sock_path);
    if (!client->sock_path) {
        close(fd);
        free(client);
        return NULL;
    }
    return client;
}

static int greetd_obj_set(lane_json *obj, const char *key, lane_json *val)
{
    if (!val) return -1;
    if (lane_json_obj_set(obj, key, val) != 0) {
        lane_json_free(val);
        return -1;
    }
    return 0;
}

static int greetd_arr_push(lane_json *arr, lane_json *val)
{
    if (!val) return -1;
    if (lane_json_arr_push(arr, val) != 0) {
        lane_json_free(val);
        return -1;
    }
    return 0;
}

static lane_json *greetd_message(const char *type)
{
    lane_json *msg = lane_json_new_obj();
    if (!msg) return NULL;
    if (greetd_obj_set(msg, "type", lane_json_new_str(type)) != 0) {
        lane_json_free(msg);
        return NULL;
    }
    return msg;
}

int lane_greetd_create_session(lane_greetd_client *client,
                               const char *username,
                               lane_greetd_response *out)
{
    if (!client || !username || !out) return -1;
    lane_json *msg = greetd_message("create_session");
    if (!msg) return -1;
    if (greetd_obj_set(msg, "username", lane_json_new_str(username)) != 0) {
        lane_json_free(msg);
        return -1;
    }
    int rc = greetd_send_json(client, msg);
    lane_json_free(msg);
    if (rc != 0) return -1;
    return greetd_recv_response(client, out);
}

int lane_greetd_post_auth_response(lane_greetd_client *client,
                                   const char *response,
                                   lane_greetd_response *out)
{
    if (!client || !out) return -1;
    int rc;
    if (!response) {
        rc = greetd_send_text(client,
            "{\"type\":\"post_auth_message_response\",\"response\":null}");
    } else {
        lane_json *msg = greetd_message("post_auth_message_response");
        if (!msg) return -1;
        if (greetd_obj_set(msg, "response", lane_json_new_str(response)) != 0) {
            lane_json_free(msg);
            return -1;
        }
        rc = greetd_send_json(client, msg);
        lane_json_free(msg);
    }
    if (rc != 0) return -1;
    return greetd_recv_response(client, out);
}

int lane_greetd_start_session(lane_greetd_client *client,
                              const char *const argv[], size_t argc)
{
    if (!client || !argv || argc == 0) return -1;
    lane_json *msg = greetd_message("start_session");
    if (!msg) return -1;
    lane_json *cmd = lane_json_new_arr();
    if (!cmd) {
        lane_json_free(msg);
        return -1;
    }
    for (size_t i = 0; i < argc; i++) {
        if (!argv[i] || greetd_arr_push(cmd, lane_json_new_str(argv[i])) != 0) {
            lane_json_free(cmd);
            lane_json_free(msg);
            return -1;
        }
    }
    if (greetd_obj_set(msg, "cmd", cmd) != 0) {
        lane_json_free(msg);
        return -1;
    }
    int rc = greetd_send_json(client, msg);
    lane_json_free(msg);
    if (client->fd >= 0) {
        close(client->fd);
        client->fd = -1;
    }
    return rc;
}

int lane_greetd_cancel_session(lane_greetd_client *client)
{
    if (!client) return -1;
    lane_json *msg = greetd_message("cancel_session");
    if (!msg) return -1;
    int rc = greetd_send_json(client, msg);
    lane_json_free(msg);
    return rc;
}

void lane_greetd_close(lane_greetd_client *client)
{
    if (!client) return;
    if (client->fd >= 0) close(client->fd);
    free(client->sock_path);
    free(client);
}

void lane_greetd_response_free(lane_greetd_response *response)
{
    greetd_response_clear(response);
}
