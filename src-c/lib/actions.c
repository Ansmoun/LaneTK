#include "lane/actions.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>

lane_actions *lane_actions_new(double button_width)
{
    lane_actions *ac = calloc(1, sizeof *ac);
    if (!ac) return NULL;
    ac->base = lane_widget_new(NULL);
    if (!ac->base) { free(ac); return NULL; }
    ac->base->cud = ac;
    ac->feedback_time = 3000;
    ac->button_width = button_width > 0 ? button_width : 140;
    ac->row_spacing = 6;
    ac->feedback_color = lane_color_rgba(0.55, 0.85, 0.60, 1.0);
    ac->feedback_error_color = lane_color_rgba(0.90, 0.40, 0.40, 1.0);
    ac->feedback_cur = ac->feedback_color;
    return ac;
}

void lane_actions_free(lane_actions *ac)
{
    if (!ac) return;
    for (int i = 0; i < ac->nactions; i++) {
        free(ac->labels[i]);
        free(ac->cmds[i]);
        free(ac->ok_msgs[i]);
        lane_widget_free(ac->buttons[i]);
    }
    free(ac->labels);
    free(ac->cmds);
    free(ac->ok_msgs);
    free(ac->buttons);
    if (ac->base) {
        ac->base->destroy = NULL;
        lane_widget_free(ac->base);
    }
    free(ac);
}

static void actions_btn_cb(lane_widget *w, double x, double y, void *ud)
{
    (void)x;
    (void)y;
    lane_actions *ac = ud;
    for (int i = 0; i < ac->nactions; i++)
        if (ac->buttons[i] == w) {
            lane_actions_trigger(ac, i);
            return;
        }
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
int lane_actions_add(lane_actions *ac, const char *label, const char *cmd,
                     const char *ok_msg)
{
    if (!ac || !label || !cmd) return -1;
    if (ac->nactions == ac->cap) {
        int ncap = ac->cap ? ac->cap * 2 : 8;
        lane_widget **nb = realloc(ac->buttons,
                                   (size_t)ncap * sizeof *nb);
        if (!nb) return -1;
        ac->buttons = nb;
        char **nl = realloc(ac->labels, (size_t)ncap * sizeof *nl);
        if (!nl) return -1;
        ac->labels = nl;
        char **nc = realloc(ac->cmds, (size_t)ncap * sizeof *nc);
        if (!nc) return -1;
        ac->cmds = nc;
        char **no = realloc(ac->ok_msgs, (size_t)ncap * sizeof *no);
        if (!no) return -1;
        ac->ok_msgs = no;
        ac->cap = ncap;
    }
    int i = ac->nactions;
    ac->labels[i] = strdup(label);
    ac->cmds[i] = strdup(cmd);
    ac->ok_msgs[i] = ok_msg ? strdup(ok_msg) : NULL;
    if (!ac->labels[i] || !ac->cmds[i]) {
        free(ac->labels[i]);
        free(ac->cmds[i]);
        free(ac->ok_msgs[i]);
        return -1;
    }
    lane_color bg = { 0.20, 0.21, 0.26, 1.0 };
    lane_color fg = { 0.90, 0.90, 0.90, 1.0 };
    lane_widget *btn = lane_button_simple_new(bg, fg, "DejaVu Sans 10",
                                       label, actions_btn_cb, ac);
    if (!btn) {
        free(ac->labels[i]);
        free(ac->cmds[i]);
        free(ac->ok_msgs[i]);
        return -1;
    }
    btn->min_w = ac->button_width;
    btn->min_h = 28;
    btn->max_h = 28;
    ac->buttons[i] = btn;
    ac->nactions++;
    return 0;
}
#pragma GCC diagnostic pop

int lane_actions_count(const lane_actions *ac)
{
    return ac ? ac->nactions : 0;
}

void lane_actions_set_run_fn(lane_actions *ac, lane_actions_run_fn cb,
                             void *ud)
{
    if (!ac) return;
    ac->on_run = cb;
    ac->ud = ud;
}

void lane_actions_feedback(lane_actions *ac, const char *text, int ok)
{
    if (!ac) return;
    snprintf(ac->feedback, sizeof ac->feedback, "%s", text ? text : "");
    ac->feedback_cur = ok ? ac->feedback_color : ac->feedback_error_color;
}

void lane_actions_clear_feedback(lane_actions *ac)
{
    if (!ac) return;
    ac->feedback[0] = '\0';
}

int lane_actions_trigger(lane_actions *ac, int idx)
{
    if (!ac || idx < 0 || idx >= ac->nactions) return 0;
    int ok;
    if (ac->on_run) {
        ok = ac->on_run(ac->labels[idx], ac->cmds[idx], ac->ud);
    } else {
        int rc = system(ac->cmds[idx]);
        ok = (rc != -1 && WIFEXITED(rc) && WEXITSTATUS(rc) == 0);
        if (ac->ok_msgs[idx])
            lane_actions_feedback(ac, ac->ok_msgs[idx], ok);
        else
            lane_actions_feedback(ac, ok ? "OK" : "Fallo", ok);
        return ok;
    }
    lane_actions_feedback(ac,
                          ac->ok_msgs[idx] ? ac->ok_msgs[idx]
                                           : (ok ? "OK" : "Fallo"),
                          ok);
    return ok;
}

void lane_actions_layout(lane_actions *ac, double x, double y,
                         double w, double h)
{
    if (!ac) return;
    ac->base->x = x;
    ac->base->y = y;
    ac->base->w = w;
    ac->base->h = h;
    double bw = ac->button_width < w ? ac->button_width : w;
    double bx = x + floor((w - bw) / 2);
    double cy = y;
    for (int i = 0; i < ac->nactions; i++) {
        lane_widget *btn = ac->buttons[i];
        double bh = btn->min_h;
        btn->x = bx;
        btn->y = cy;
        btn->w = bw;
        btn->h = bh;
        cy += bh + ac->row_spacing;
    }
    (void)h;
}

void lane_actions_draw(lane_actions *ac, lane_draw *d)
{
    if (!ac || !d) return;
    for (int i = 0; i < ac->nactions; i++) {
        lane_widget *btn = ac->buttons[i];
        if (btn->draw) btn->draw(btn, d);
    }
    if (ac->feedback[0])
        lane_draw_text(d, ac->base->x + 4, ac->base->y + ac->base->h - 16,
                       "DejaVu Sans 10", ac->feedback_cur, ac->feedback);
}

int lane_actions_click(lane_actions *ac, double x, double y)
{
    if (!ac) return 0;
    for (int i = 0; i < ac->nactions; i++) {
        lane_widget *btn = ac->buttons[i];
        if (x >= btn->x && x < btn->x + btn->w &&
            y >= btn->y && y < btn->y + btn->h) {
            lane_actions_trigger(ac, i);
            return 1;
        }
    }
    return 0;
}
