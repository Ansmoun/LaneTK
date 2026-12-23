#ifndef LANE_LOOP_H
#define LANE_LOOP_H

typedef struct lane_loop lane_loop;

typedef void (*lane_loop_fd_cb)(lane_loop *l, int fd, void *ud);
typedef void (*lane_loop_timer_cb)(lane_loop *l, void *ud);

long long lane_loop_now_ms(void);
lane_loop *lane_loop_new(void);
void lane_loop_free(lane_loop *l);
int lane_loop_add_fd(lane_loop *l, int fd, int events, lane_loop_fd_cb cb, void *ud);
int lane_loop_mod_fd(lane_loop *l, int fd, int events);
void lane_loop_del_fd(lane_loop *l, int fd);
int lane_loop_add_timer(lane_loop *l, int timeout_ms, int repeat, lane_loop_timer_cb cb, void *ud);
void lane_loop_del_timer(lane_loop *l, int id);
void lane_loop_quit(lane_loop *l);
void lane_loop_run(lane_loop *l);

#endif
