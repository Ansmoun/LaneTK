#ifndef LANE_GREETD_H
#define LANE_GREETD_H

#include <stddef.h>
#include "lane/json.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lane_greetd_client lane_greetd_client;

typedef enum {
    LANE_GREETD_AUTH_MESSAGE = 0,
    LANE_GREETD_SUCCESS,
    LANE_GREETD_ERROR,
    LANE_GREETD_IO_ERROR,
    LANE_GREETD_PARSE_ERROR,
    LANE_GREETD_UNKNOWN
} lane_greetd_kind;

typedef struct {
    lane_greetd_kind kind;
    char *auth_message_type;
    char *auth_message;
    char *error_type;
    char *description;
    lane_json *raw;
} lane_greetd_response;

lane_greetd_client *lane_greetd_connect(const char *sock_path);
int lane_greetd_create_session(lane_greetd_client *client,
                               const char *username,
                               lane_greetd_response *out);
int lane_greetd_post_auth_response(lane_greetd_client *client,
                                   const char *response,
                                   lane_greetd_response *out);
int lane_greetd_start_session(lane_greetd_client *client,
                              const char *const argv[], size_t argc);
int lane_greetd_cancel_session(lane_greetd_client *client);
void lane_greetd_close(lane_greetd_client *client);
void lane_greetd_response_free(lane_greetd_response *response);

#ifdef __cplusplus
}
#endif

#endif
