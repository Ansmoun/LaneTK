#include "lane/server.h"
#include "lane/log.h"

#define LANE_LOGE_TAG(t, ...) LANE_LOGE(t, __VA_ARGS__)
#include "lane/window.h"

#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define LANE_SERVER_MAX_WINDOWS 64
#define LANE_SERVER_MAX_TIMERS 64
#define LANE_SERVER_MAX_FDS 32

typedef struct {
    int id;
    int active;
    int one_shot;
    long long next_at;
    long long interval;
    lane_server_timer_cb cb;
    void *ud;
} lane_srv_timer;

typedef struct {
    int id;
    int fd;
    int active;
    lane_server_fd_cb cb;
    void *ud;
} lane_srv_fd;

struct lane_server {
    xcb_connection_t *c;
    xcb_screen_t *screen;
    xcb_visualtype_t *visual;
    int fd;

    lane_win *windows[LANE_SERVER_MAX_WINDOWS];
    int nwindows;

    lane_srv_timer timers[LANE_SERVER_MAX_TIMERS];
    int next_timer_id;
    lane_srv_fd fds[LANE_SERVER_MAX_FDS];
    int next_fd_id;

    long long input_blocked_until;
    char *trigger_path;
    lane_server_trigger_cb trigger_cb;
    void *trigger_ud;
    lane_server_root_ev_cb root_cb;
    void *root_ud;
    lane_server_root_ev_cb hook_cb;
    void *hook_ud;

    int running;
    int exit_on_empty;

    long long last_input_ms;
};

static long long srv_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

lane_server *lane_server_open(const char *disp)
{
    lane_server *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->c = xcb_connect(disp, NULL);
    if (!s->c || xcb_connection_has_error(s->c)) {
        if (s->c) xcb_disconnect(s->c);
        free(s);
        return NULL;
    }
    xcb_screen_iterator_t it = xcb_setup_roots_iterator(xcb_get_setup(s->c));
    if (it.rem == 0) {
        xcb_disconnect(s->c);
        free(s);
        return NULL;
    }
    s->screen = it.data;
    s->visual = NULL;
    xcb_depth_iterator_t dit = xcb_screen_allowed_depths_iterator(s->screen);
    for (; dit.rem; xcb_depth_next(&dit)) {
        xcb_visualtype_iterator_t vit = xcb_depth_visuals_iterator(dit.data);
        for (; vit.rem; xcb_visualtype_next(&vit)) {
            if (vit.data->visual_id == s->screen->root_visual) {
                s->visual = vit.data;
                break;
            }
        }
        if (s->visual) break;
    }
    s->fd = xcb_get_file_descriptor(s->c);
    s->exit_on_empty = 1;
    s->last_input_ms = srv_now_ms();
    return s;
}

void lane_server_free(lane_server *s)
{
    if (!s) return;
    for (int i = 0; i < s->nwindows; i++)
        lane_win_free(s->windows[i]);
    if (s->c) {
        xcb_disconnect(s->c);
        s->c = NULL;
    }
    free(s->trigger_path);
    free(s);
}

xcb_connection_t *lane_server_conn(const lane_server *s) { return s ? s->c : NULL; }
xcb_screen_t *lane_server_screen(const lane_server *s) { return s ? s->screen : NULL; }
xcb_visualtype_t *lane_server_visual(lane_server *s) { return s ? s->visual : NULL; }
int lane_server_fd(const lane_server *s) { return s ? s->fd : -1; }
xcb_window_t lane_server_root(const lane_server *s)
{
    return s && s->screen ? s->screen->root : XCB_NONE;
}

xcb_atom_t lane_server_atom(lane_server *s, const char *name)
{
    if (!s || !name) return XCB_ATOM_NONE;
    xcb_intern_atom_cookie_t ck =
        xcb_intern_atom(s->c, 0, (uint16_t)strlen(name), name);
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(s->c, ck, NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

void lane_server_add_window(lane_server *s, lane_win *w)
{
    if (!s || !w || s->nwindows >= LANE_SERVER_MAX_WINDOWS) return;
    for (int i = 0; i < s->nwindows; i++)
        if (s->windows[i] == w) return;
    s->windows[s->nwindows++] = w;
}

void lane_server_remove_window(lane_server *s, lane_win *w)
{
    if (!s || !w) return;
    for (int i = 0; i < s->nwindows; i++) {
        if (s->windows[i] == w) {
            s->windows[i] = s->windows[s->nwindows - 1];
            s->nwindows--;
            return;
        }
    }
}

int lane_server_window_count(const lane_server *s)
{
    return s ? s->nwindows : 0;
}

lane_win *lane_server_window_at(lane_server *s, int idx)
{
    if (!s || idx < 0 || idx >= s->nwindows) return NULL;
    return s->windows[idx];
}

void lane_server_block_input(lane_server *s, int ms)
{
    if (!s) return;
    s->input_blocked_until = srv_now_ms() + (ms > 0 ? ms : 150);
}

int lane_server_input_blocked(const lane_server *s)
{
    if (!s || s->input_blocked_until == 0) return 0;
    return srv_now_ms() < s->input_blocked_until;
}

long long lane_server_last_input_ms(const lane_server *s)
{
    return s ? s->last_input_ms : 0;
}

int lane_server_query_pointer(lane_server *s, int *root_x, int *root_y)
{
    if (!s || !s->screen) return -1;
    xcb_query_pointer_cookie_t ck = xcb_query_pointer(s->c, s->screen->root);
    xcb_query_pointer_reply_t *r = xcb_query_pointer_reply(s->c, ck, NULL);
    if (!r) return -1;
    if (root_x) *root_x = r->root_x;
    if (root_y) *root_y = r->root_y;
    free(r);
    return 0;
}

int lane_server_add_timer(lane_server *s, int delay_ms, int one_shot,
                          lane_server_timer_cb cb, void *ud)
{
    if (!s || !cb || delay_ms < 0) return -1;
    for (int i = 0; i < LANE_SERVER_MAX_TIMERS; i++) {
        lane_srv_timer *t = &s->timers[i];
        if (t->active) continue;
        t->id = ++s->next_timer_id;
        t->active = 1;
        t->one_shot = one_shot;
        t->interval = delay_ms;
        t->next_at = srv_now_ms() + delay_ms;
        t->cb = cb;
        t->ud = ud;
        return t->id;
    }
    return -1;
}

int lane_server_add_timeout(lane_server *s, int delay_ms,
                            lane_server_timer_cb cb, void *ud)
{
    return lane_server_add_timer(s, delay_ms, 1, cb, ud);
}

void lane_server_flush(lane_server *s)
{
    if (s && s->c) xcb_flush(s->c);
}

void lane_server_del_timer(lane_server *s, int id)
{
    if (!s || id <= 0) return;
    for (int i = 0; i < LANE_SERVER_MAX_TIMERS; i++) {
        if (s->timers[i].active && s->timers[i].id == id) {
            s->timers[i].active = 0;
            return;
        }
    }
}

void lane_server_cancel_all_timers(lane_server *s)
{
    if (!s) return;
    for (int i = 0; i < LANE_SERVER_MAX_TIMERS; i++)
        s->timers[i].active = 0;
}

int lane_server_add_fd(lane_server *s, int fd, lane_server_fd_cb cb,
                       void *ud)
{
    if (!s || fd < 0) return -1;
    for (int i = 0; i < LANE_SERVER_MAX_FDS; i++) {
        lane_srv_fd *e = &s->fds[i];
        if (e->active) continue;
        e->id = ++s->next_fd_id;
        e->fd = fd;
        e->active = 1;
        e->cb = cb;
        e->ud = ud;
        return e->id;
    }
    return -1;
}

void lane_server_del_fd(lane_server *s, int handle)
{
    if (!s || handle <= 0) return;
    for (int i = 0; i < LANE_SERVER_MAX_FDS; i++) {
        if (s->fds[i].active && s->fds[i].id == handle) {
            s->fds[i].active = 0;
            return;
        }
    }
}

void lane_server_watch_trigger(lane_server *s, const char *path,
                               lane_server_trigger_cb cb, void *ud)
{
    if (!s) return;
    free(s->trigger_path);
    s->trigger_path = path ? strdup(path) : NULL;
    s->trigger_cb = cb;
    s->trigger_ud = ud;
}

void lane_server_on_root_event(lane_server *s, lane_server_root_ev_cb cb,
                               void *ud)
{
    if (!s) return;
    s->root_cb = cb;
    s->root_ud = ud;
}

static int srv_process_events(lane_server *s);
static void srv_run_timers(lane_server *s);

void lane_server_set_event_hook(lane_server *s, lane_server_root_ev_cb cb,
                                void *ud)
{
    if (!s) return;
    s->hook_cb = cb;
    s->hook_ud = ud;
}

int lane_server_pump(lane_server *s)
{
    if (!s) return 0;
    int n = srv_process_events(s);
    srv_run_timers(s);
    return n;
}

void lane_server_stop(lane_server *s)
{
    if (s) s->running = 0;
}

static int srv_process_events(lane_server *s)
{
    int processed = 0;
    xcb_generic_event_t *ev;
    while ((ev = xcb_poll_for_event(s->c)) != NULL) {
        int etype = ev->response_type & 0x7f;
        xcb_window_t wid = XCB_NONE;
        switch (etype) {
        case XCB_EXPOSE:
        case XCB_CONFIGURE_NOTIFY:
        case XCB_DESTROY_NOTIFY:
        case XCB_UNMAP_NOTIFY:
        case XCB_MAP_NOTIFY:
        case XCB_REPARENT_NOTIFY:
        case XCB_PROPERTY_NOTIFY:
        case XCB_CLIENT_MESSAGE:
        case XCB_VISIBILITY_NOTIFY:
        case XCB_FOCUS_IN:
        case XCB_FOCUS_OUT:
            wid = ((xcb_expose_event_t *)ev)->window;
            break;
        case XCB_KEY_PRESS:
        case XCB_KEY_RELEASE:
            wid = ((xcb_key_press_event_t *)ev)->event;
            break;
        case XCB_BUTTON_PRESS:
        case XCB_BUTTON_RELEASE:
            wid = ((xcb_button_press_event_t *)ev)->event;
            break;
        case XCB_MOTION_NOTIFY:
            wid = ((xcb_motion_notify_event_t *)ev)->event;
            break;
        case XCB_ENTER_NOTIFY:
        case XCB_LEAVE_NOTIFY:
            wid = ((xcb_enter_notify_event_t *)ev)->event;
            break;
        case XCB_SELECTION_NOTIFY:
            wid = ((xcb_selection_notify_event_t *)ev)->requestor;
            break;
        case XCB_SELECTION_REQUEST:
            wid = ((xcb_selection_request_event_t *)ev)->owner;
            break;
        default:
            break;
        }

        processed = 1;

        if (s->hook_cb) s->hook_cb(s, etype, ev, s->hook_ud);

        switch (etype) {
        case XCB_KEY_PRESS:
        case XCB_KEY_RELEASE:
        case XCB_BUTTON_PRESS:
        case XCB_BUTTON_RELEASE:
        case XCB_MOTION_NOTIFY:
        case XCB_ENTER_NOTIFY:
        case XCB_LEAVE_NOTIFY:
            s->last_input_ms = srv_now_ms();
            break;
        default:
            break;
        }

        lane_win *w = NULL;
        for (int i = 0; i < s->nwindows; i++) {
            if (lane_win_id(s->windows[i]) == wid) {
                w = s->windows[i];
                break;
            }
        }
        if (w) {
            lane_win_dispatch(w, etype, ev);
        } else if (wid == s->screen->root && s->root_cb) {
            s->root_cb(s, etype, ev, s->root_ud);
        }
        free(ev);
    }
    return processed;
}

static void srv_run_timers(lane_server *s)
{
    long long now = srv_now_ms();
    for (int i = 0; i < LANE_SERVER_MAX_TIMERS; i++) {
        lane_srv_timer *t = &s->timers[i];
        if (!t->active || now < t->next_at) continue;
        if (t->one_shot) {
            t->active = 0;
        } else {
            t->next_at = now + t->interval;
        }
        t->cb(s, t->ud);
    }
}

static void srv_check_trigger(lane_server *s)
{
    if (!s->trigger_path || !s->trigger_cb) return;
    FILE *f = fopen(s->trigger_path, "r");
    if (!f) return;
    char line[256] = { 0 };
    if (fgets(line, sizeof line, f) && line[0] != '\0') {
        size_t n = strlen(line);
        if (n && line[n - 1] == '\n') line[n - 1] = '\0';
    } else {
        snprintf(line, sizeof line, "toggle");
    }
    fclose(f);
    unlink(s->trigger_path);
    s->trigger_cb(s, line, s->trigger_ud);
}

static int srv_next_timeout(lane_server *s)
{
    long long earliest = -1;
    long long now = srv_now_ms();
    for (int i = 0; i < LANE_SERVER_MAX_TIMERS; i++) {
        lane_srv_timer *t = &s->timers[i];
        if (!t->active) continue;
        if (earliest < 0 || t->next_at < earliest) earliest = t->next_at;
    }
    if (earliest < 0)
        return s->trigger_path ? 200 : -1;
    long long delay = earliest - now;
    if (delay < 0) delay = 0;
    if (s->trigger_path && delay > 200) delay = 200;
    return (int)delay;
}

void lane_server_run(lane_server *s)
{
    if (!s) return;
    s->running = 1;
    while (s->running) {
        if (s->exit_on_empty && s->nwindows == 0) {
            lane_server_cancel_all_timers(s);
            break;
        }

        int processed = srv_process_events(s);
        int timeout = processed ? 0 : srv_next_timeout(s);

        struct pollfd pfds[LANE_SERVER_MAX_FDS + 1];
        int map[LANE_SERVER_MAX_FDS + 1];
        int n = 0;
        pfds[n].fd = s->fd;
        pfds[n].events = POLLIN;
        map[n] = -1;
        n++;
        for (int i = 0; i < LANE_SERVER_MAX_FDS; i++) {
            if (!s->fds[i].active) continue;
            pfds[n].fd = s->fds[i].fd;
            pfds[n].events = POLLIN;
            map[n] = i;
            n++;
        }

        int pr = poll(pfds, (nfds_t)n, timeout);
        if (pr < 0) continue;

        if (pfds[0].revents & (POLLHUP | POLLERR)) {
            LANE_LOGE("server", "fd de XCB roto, cerrando");
            s->running = 0;
            break;
        }
        if (pfds[0].revents & POLLIN)
            srv_process_events(s);
        for (int i = 1; i < n; i++) {
            if (pfds[i].revents & (POLLIN | POLLHUP | POLLERR)) {
                lane_srv_fd *e = &s->fds[map[i]];
                if (e->active && e->cb) e->cb(s, e->fd, e->ud);
            }
        }

        srv_run_timers(s);
        srv_check_trigger(s);

        for (int i = 0; i < s->nwindows; i++)
            lane_win_draw(s->windows[i]);
    }

    for (int i = s->nwindows - 1; i >= 0; i--)
        lane_win_close(s->windows[i], "server shutdown");
}
