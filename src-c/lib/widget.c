#include "lane/widget.h"
#include "lane/window.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    lane_color bg;
} panel_data;

typedef struct {
    char *font_desc;
    lane_color color;
    char *text;
} label_data;

typedef struct {
    char *font_desc;
    lane_color bg;
    lane_color fg;
    char *text;
} button_data;

lane_widget *lane_widget_new(lane_widget_draw_fn draw)
{
    lane_widget *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->visible = 1;
    w->min_w = 0;
    w->min_h = 0;
    w->max_w = 10000;
    w->max_h = 10000;
    w->draw = draw;
    return w;
}

void lane_widget_free(lane_widget *w)
{
    if (!w) return;
    for (int i = 0; i < w->nchildren; i++) lane_widget_free(w->children[i]);
    free(w->children);
    if (w->destroy) {
        w->destroy(w);
    } else {
        free(w->ud);
    }
    free(w);
}

void lane_widget_add_child(lane_widget *parent, lane_widget *child)
{
    if (!parent || !child) return;
    if (parent->nchildren == parent->capchildren) {
        int cap = parent->capchildren ? parent->capchildren * 2 : 4;
        lane_widget **nc = realloc(parent->children, (size_t)cap * sizeof *nc);
        if (!nc) return;
        parent->children = nc;
        parent->capchildren = cap;
    }
    child->parent = parent;
    if (parent->window) lane_widget_set_window(child, parent->window);
    parent->children[parent->nchildren++] = child;
}

void lane_widget_set_window(lane_widget *w, struct lane_win *window)
{
    if (!w) return;
    w->window = window;
    for (int i = 0; i < w->nchildren; i++)
        lane_widget_set_window(w->children[i], window);
}

void lane_widget_layout(lane_widget *w, double x0, double y0,
                        double x1, double y1)
{
    if (!w) return;
    w->x = x0;
    w->y = y0;
    w->w = x1 - x0;
    w->h = y1 - y0;
    if (w->layout) w->layout(w, x0, y0, x1, y1);
}

void lane_widget_ask_min_max(const lane_widget *w, double minw, double minh,
                             double maxw, double maxh, double *out_minw,
                             double *out_minh, double *out_maxw,
                             double *out_maxh)
{
    if (!w) return;
    if (w->measure) {
        w->measure(w, minw, minh, maxw, maxh,
                   out_minw, out_minh, out_maxw, out_maxh);
        return;
    }
    if (out_minw) *out_minw = minw + w->min_w;
    if (out_minh) *out_minh = minh + w->min_h;
    if (out_maxw) *out_maxw = maxw + w->max_w;
    if (out_maxh) *out_maxh = maxh + w->max_h;
}

void lane_widget_get_rect(const lane_widget *w, double *x0, double *y0,
                          double *x1, double *y1)
{
    if (!w) return;
    if (x0) *x0 = w->x;
    if (y0) *y0 = w->y;
    if (x1) *x1 = w->x + w->w;
    if (y1) *y1 = w->y + w->h;
}

double lane_widget_get_width(const lane_widget *w)
{
    return w ? w->w : 0;
}

double lane_widget_get_height(const lane_widget *w)
{
    return w ? w->h : 0;
}

void lane_widget_damage(lane_widget *w)
{
    if (!w || !w->window) return;
    lane_win_add_damage((lane_win *)w->window, w->x, w->y,
                        w->x + w->w, w->y + w->h);
}

void lane_widget_invalidate_layout(lane_widget *w)
{
    if (!w || !w->window) return;
    lane_win *win = (lane_win *)w->window;
    lane_win_damage_all(win);
    lane_win_relayout(win);
    lane_win_draw(win);
}

void lane_widget_set_hover(lane_widget *w, int value)
{
    if (!w) return;
    value = !!value;
    if (w->hover == value) return;
    w->hover = value;
    if (w->on_hover) w->on_hover(w, value, w->event_ud);
    if (w->hover_visual) lane_widget_damage(w);
}

void lane_widget_set_pressed(lane_widget *w, int value)
{
    if (!w) return;
    value = !!value;
    if (w->pressed == value) return;
    w->pressed = value;
    if (w->on_press) w->on_press(w, value, w->event_ud);
    if (w->pressed_visual) lane_widget_damage(w);
}

void lane_widget_set_focused(lane_widget *w, int value)
{
    if (!w) return;
    value = !!value;
    if (w->focused == value) return;
    w->focused = value;
    if (w->on_focus) w->on_focus(w, value, w->event_ud);
}

lane_widget *lane_widget_hit(lane_widget *w, double x, double y)
{
    if (!w || !w->visible) return NULL;
    if (x < w->x || y < w->y || x >= w->x + w->w || y >= w->y + w->h) return NULL;
    for (int i = w->nchildren - 1; i >= 0; i--) {
        lane_widget *hit = lane_widget_hit(w->children[i], x, y);
        if (hit) return hit;
    }
    return w;
}

int lane_widget_click(lane_widget *root, double x, double y)
{
    lane_widget *hit = lane_widget_hit(root, x, y);
    if (!hit || !hit->on_click) return 0;
    hit->on_click(hit, x, y, hit->cud);
    return 1;
}

void lane_widget_render(lane_widget *root, lane_draw *d)
{
    if (!root || !root->visible) return;
    if (root->draw) root->draw(root, d);
    for (int i = 0; i < root->nchildren; i++) lane_widget_render(root->children[i], d);
}

static void panel_draw(lane_widget *w, lane_draw *d)
{
    panel_data *pd = w->ud;
    lane_draw_rect(d, w->x, w->y, w->w, w->h, pd->bg);
}

lane_widget *lane_panel_new(lane_color bg)
{
    lane_widget *w = lane_widget_new(panel_draw);
    if (!w) return NULL;
    panel_data *pd = calloc(1, sizeof *pd);
    if (!pd) {
        free(w);
        return NULL;
    }
    pd->bg = bg;
    w->ud = pd;
    return w;
}

static void measure_text(const char *font_desc, const char *text,
                         double *tw, double *th)
{
    lane_draw d;
    *tw = 0;
    *th = 0;
    if (lane_draw_init_image(&d, 1, 1) != 0) return;
    lane_draw_text_extent(&d, font_desc, text, tw, th);
    lane_draw_finish(&d);
}

static void label_measure(lane_widget *w)
{
    label_data *ld = w->ud;
    double tw, th;
    measure_text(ld->font_desc, ld->text, &tw, &th);
    w->min_w = tw;
    w->min_h = th;
    w->max_w = 10000;
    w->max_h = 10000;
}

static void label_draw(lane_widget *w, lane_draw *d)
{
    label_data *ld = w->ud;
    lane_draw_text(d, w->x, w->y, ld->font_desc, ld->color, ld->text);
}

static void label_destroy(lane_widget *w)
{
    label_data *ld = w->ud;
    free(ld->font_desc);
    free(ld->text);
    free(ld);
}

lane_widget *lane_label_new(const char *font_desc, lane_color color, const char *text)
{
    lane_widget *w = lane_widget_new(label_draw);
    if (!w) return NULL;
    label_data *ld = calloc(1, sizeof *ld);
    if (!ld) {
        free(w);
        return NULL;
    }
    ld->font_desc = font_desc ? strdup(font_desc) : NULL;
    ld->color = color;
    ld->text = strdup(text ? text : "");
    w->ud = ld;
    w->destroy = label_destroy;
    label_measure(w);
    return w;
}

void lane_label_set_text(lane_widget *label, const char *text)
{
    label_data *ld = label->ud;
    char *nt = strdup(text ? text : "");
    if (!nt) return;
    free(ld->text);
    ld->text = nt;
    label_measure(label);
}

const char *lane_label_get_text(lane_widget *label)
{
    return ((label_data *)label->ud)->text;
}

static void button_draw(lane_widget *w, lane_draw *d)
{
    button_data *bd = w->ud;
    lane_draw_rect(d, w->x, w->y, w->w, w->h, bd->bg);
    double tw = 0, th = 0;
    lane_draw_text_extent(d, bd->font_desc, bd->text, &tw, &th);
    double tx = w->x + (w->w - tw) / 2;
    double ty = w->y + (w->h - th) / 2;
    lane_draw_text(d, tx, ty, bd->font_desc, bd->fg, bd->text);
}

static void button_destroy(lane_widget *w)
{
    button_data *bd = w->ud;
    free(bd->font_desc);
    free(bd->text);
    free(bd);
}

lane_widget *lane_button_simple_new(lane_color bg, lane_color fg, const char *font_desc, const char *text, lane_widget_click_fn cb, void *ud)
{
    lane_widget *w = lane_widget_new(button_draw);
    if (!w) return NULL;
    button_data *bd = calloc(1, sizeof *bd);
    if (!bd) {
        free(w);
        return NULL;
    }
    bd->font_desc = font_desc ? strdup(font_desc) : NULL;
    bd->bg = bg;
    bd->fg = fg;
    bd->text = strdup(text ? text : "");
    w->ud = bd;
    w->destroy = button_destroy;
    w->on_click = cb;
    w->cud = ud;
    double tw, th;
    measure_text(bd->font_desc, bd->text, &tw, &th);
    w->min_w = tw + 32;
    w->min_h = th + 16;
    w->max_w = w->min_w;
    w->max_h = w->min_h;
    return w;
}
