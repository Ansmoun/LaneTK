#ifndef LANE_ACTIONS_H
#define LANE_ACTIONS_H

#include "lane/widget.h"

typedef int (*lane_actions_run_fn)(const char *label, const char *cmd,
                                   void *ud);

typedef struct lane_actions lane_actions;

struct lane_actions {
    lane_widget *base;
    lane_widget **buttons;
    char **labels;
    char **cmds;
    char **ok_msgs;
    int nactions, cap;
    double feedback_time, button_width, row_spacing;
    lane_color feedback_color, feedback_error_color;
    char feedback[256];
    lane_color feedback_cur;
    lane_actions_run_fn on_run;
    void *ud;
};

lane_actions *lane_actions_new(double button_width);
void lane_actions_free(lane_actions *ac);

int lane_actions_add(lane_actions *ac, const char *label, const char *cmd,
                     const char *ok_msg);
int lane_actions_count(const lane_actions *ac);
void lane_actions_set_run_fn(lane_actions *ac, lane_actions_run_fn cb,
                             void *ud);
int lane_actions_trigger(lane_actions *ac, int idx);
void lane_actions_feedback(lane_actions *ac, const char *text, int ok);
void lane_actions_clear_feedback(lane_actions *ac);

void lane_actions_layout(lane_actions *ac, double x, double y,
                         double w, double h);
void lane_actions_draw(lane_actions *ac, lane_draw *d);
int lane_actions_click(lane_actions *ac, double x, double y);

#endif
