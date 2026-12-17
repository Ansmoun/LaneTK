#include "lane/scroll.h"
#include "lane/log.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static double clampd(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

lane_scrollview *lane_scrollview_new(double row_height,
                                     lane_scroll_draw_row_fn draw_row)
{
    lane_scrollview *v = calloc(1, sizeof *v);
    if (!v) return NULL;
    v->base = lane_widget_new(NULL);
    if (!v->base) { free(v); return NULL; }
    v->row_height = row_height > 0.5 ? row_height : 18.0;
    v->draw_row = draw_row;
    v->hover_idx = -1;
    v->base->w = 100;
    v->base->h = 100;
    return v;
}

lane_scrollview *lane_scrollview_new_content(lane_widget *content,
                                             double content_h)
{
    lane_scrollview *v = lane_scrollview_new(18.0, NULL);
    if (!v) return NULL;
    v->content = content;
    v->content_h = content_h;
    if (content) lane_widget_add_child(v->base, content);
    return v;
}

static void sv_destroy(lane_widget *w) { (void)w; }

void lane_scrollview_free(lane_scrollview *v)
{
    if (!v) return;
    free(v->items);
    v->base->destroy = sv_destroy;
    lane_widget_free(v->base);
    free(v);
}

static void sv_notify(lane_scrollview *v, int silent)
{
    if (silent) return;
    if (v->on_change)
        v->on_change(v, v->offset, v->offset_max, v->offset_x,
                     v->offset_x_max, v->change_ud);
}

static void sv_recalc_offset_x_max(lane_scrollview *v)
{
    double visible = v->base->w;
    double m = v->content_w - visible;
    if (m < 0) m = 0;
    v->offset_x_max = m;
    v->offset_x = clampd(v->offset_x, 0, m);
}

static void sv_recalc_max(lane_scrollview *v)
{
    double view_h = v->base->h;
    if (v->content)
        v->offset_max = fmax(0, v->content_h - view_h);
    else
        v->offset_max = fmax(0, (double)v->nitems * v->row_height - view_h);
    if (v->offset > v->offset_max) v->offset = v->offset_max;
    sv_recalc_offset_x_max(v);
}

void lane_scrollview_set_items(lane_scrollview *v, void **items, int n)
{
    if (!v || n < 0) return;
    free(v->items);
    v->capitems = n;
    v->nitems = n;
    if (n > 0) {
        v->items = malloc((size_t)n * sizeof *v->items);
        if (v->items) memcpy(v->items, items, (size_t)n * sizeof *v->items);
        else v->nitems = 0;
    } else {
        v->items = NULL;
    }
    v->hover_idx = -1;
    sv_recalc_max(v);
    sv_notify(v, 0);
}

int lane_scrollview_count(const lane_scrollview *v)
{
    return v ? v->nitems : 0;
}

void *lane_scrollview_item_at(const lane_scrollview *v, int idx)
{
    if (!v || idx < 0 || idx >= v->nitems) return NULL;
    return v->items[idx];
}

void lane_scrollview_set_content_height(lane_scrollview *v, double h)
{
    if (!v) return;
    if (h < 0) h = 0;
    if (h == v->content_h) return;
    v->content_h = h;
    sv_recalc_max(v);
    lane_scrollview_set_offset(v, v->offset, 0);
}

void lane_scrollview_set_offset(lane_scrollview *v, double px, int silent)
{
    if (!v) return;
    px = clampd(px, 0, v->offset_max);
    if (fabs(px - v->offset) < 0.01) return;
    v->offset = px;
    sv_notify(v, silent);
}

double lane_scrollview_offset(const lane_scrollview *v)
{
    return v ? v->offset : 0;
}

double lane_scrollview_offset_max(const lane_scrollview *v)
{
    return v ? v->offset_max : 0;
}

void lane_scrollview_set_offset_x(lane_scrollview *v, double px, int silent)
{
    if (!v) return;
    px = clampd(px, 0, v->offset_x_max);
    if (px == v->offset_x) return;
    v->offset_x = px;
    sv_notify(v, silent);
}

double lane_scrollview_offset_x(const lane_scrollview *v)
{
    return v ? v->offset_x : 0;
}

void lane_scrollview_set_content_width(lane_scrollview *v, double w)
{
    if (!v) return;
    if (w < 0) w = 0;
    if (w == v->content_w) return;
    v->content_w = w;
    sv_recalc_offset_x_max(v);
    lane_scrollview_set_offset_x(v, v->offset_x, 0);
}

void lane_scrollview_set_view_size(lane_scrollview *v, double w, double h)
{
    if (!v) return;
    if (w > 0) v->base->w = w;
    if (h > 0) v->base->h = h;
    sv_recalc_max(v);
    lane_scrollview_set_offset(v, v->offset, 0);
}

void lane_scrollview_set_bg(lane_scrollview *v, lane_color c)
{
    if (!v) return;
    v->bg = c;
    v->has_bg = 1;
}

void lane_scrollview_set_change_cb(lane_scrollview *v,
                                   lane_scroll_change_fn cb, void *ud)
{
    if (!v) return;
    v->on_change = cb;
    v->change_ud = ud;
}

int lane_scrollview_index_at(const lane_scrollview *v, double local_y)
{
    if (!v || v->content || v->nitems == 0) return -1;
    int idx = (int)((local_y + v->offset) / v->row_height);
    if (idx < 0 || idx >= v->nitems) return -1;
    return idx;
}

void lane_scrollview_wheel(lane_scrollview *v, int direction)
{
    if (!v) return;
    if (direction == 4)
        lane_scrollview_set_offset(v, v->offset - v->row_height * 3.0, 0);
    else if (direction == 5)
        lane_scrollview_set_offset(v, v->offset + v->row_height * 3.0, 0);
}

void lane_scrollview_press(lane_scrollview *v, double local_x,
                           double local_y, int button)
{
    (void)local_x;
    if (!v || v->content) return;
    int idx = lane_scrollview_index_at(v, local_y);
    if (idx < 0) {
        if (button == 1 && v->on_blank_click)
            v->on_blank_click(v, NULL, -1, v->click_ud);
        return;
    }
    if (button == 1 && v->on_click)
        v->on_click(v, v->items[idx], idx, v->click_ud);
    else if (button == 3 && v->on_right_click)
        v->on_right_click(v, v->items[idx], idx, v->click_ud);
}

void lane_scrollview_draw(lane_scrollview *v, lane_draw *d, double x,
                          double y, double w, double h)
{
    if (!v || !d) return;
    lane_draw_rect(d, x, y, w, h, v->has_bg ? v->bg
                                            : lane_color_rgba(0, 0, 0, 0));

    if (v->content) {
        lane_widget_render(v->content, d);
        return;
    }

    double row_h = v->row_height;
    if (v->nitems <= 0 || !v->draw_row || row_h < 0.5) return;

    int first = (int)floor(v->offset / row_h);
    int last = first + (int)ceil(h / row_h);
    if (last > v->nitems - 1) last = v->nitems - 1;
    double y0 = y - (v->offset - first * row_h);

    for (int i = first; i <= last; i++) {
        int idx = i;
        double ry = y0 + (i - first) * row_h;
        if (ry + row_h < y || ry > y + h) continue;
        v->draw_row(d, v->items[idx], idx + 1, ry, row_h, w,
                    v->hover_idx == idx + 1, v, v->offset_x);
    }
}

lane_scrollbar *lane_scrollbar_new(int vertical, double thickness)
{
    lane_scrollbar *b = calloc(1, sizeof *b);
    if (!b) return NULL;
    b->base = lane_widget_new(NULL);
    if (!b->base) { free(b); return NULL; }
    b->vertical = vertical;
    b->thickness = thickness > 0.5 ? thickness : 20.0;
    b->handle_r = 5.0;
    b->step = 60.0;
    b->color_track = lane_color_rgba(0.31, 0.29, 0.27, 1.0);
    b->color_handle = lane_color_rgba(0.56, 0.75, 0.49, 1.0);
    b->auto_hide = 1;
    b->length = 200.0;
    b->base->w = vertical ? b->thickness : b->length;
    b->base->h = vertical ? b->length : b->thickness;
    return b;
}

static void sb_destroy(lane_widget *w) { (void)w; }

void lane_scrollbar_free(lane_scrollbar *b)
{
    if (!b) return;
    b->base->destroy = sb_destroy;
    lane_widget_free(b->base);
    free(b);
}

int lane_scrollbar_is_visible(const lane_scrollbar *b)
{
    if (!b) return 0;
    if (!b->auto_hide) return 1;
    return b->offset_max > 0;
}

void lane_scrollbar_set_auto_hide(lane_scrollbar *b, int v)
{
    if (b) b->auto_hide = v;
}

void lane_scrollbar_set_colors(lane_scrollbar *b, lane_color track,
                               lane_color handle)
{
    if (!b) return;
    b->color_track = track;
    b->color_handle = handle;
}

void lane_scrollbar_set_change_cb(lane_scrollbar *b,
                                  void (*cb)(lane_scrollbar *, double, void *),
                                  void *ud)
{
    if (!b) return;
    b->on_change = cb;
    b->ud = ud;
}

static void sb_notify(lane_scrollbar *b, int silent)
{
    if (silent) return;
    if (b->on_change) b->on_change(b, b->offset, b->ud);
}

void lane_scrollbar_set_offset(lane_scrollbar *b, double px, int silent)
{
    if (!b) return;
    px = clampd(px, 0, b->offset_max);
    if (fabs(px - b->offset) < 0.01) return;
    b->offset = px;
    sb_notify(b, silent);
}

void lane_scrollbar_set_offset_max(lane_scrollbar *b, double px)
{
    if (!b) return;
    if (px < 0) px = 0;
    b->offset_max = px;
    if (b->offset > b->offset_max) b->offset = b->offset_max;
}

void lane_scrollbar_set_step(lane_scrollbar *b, double px)
{
    if (b && px > 0) b->step = px;
}

double lane_scrollbar_offset_get(const lane_scrollbar *b)
{
    return b ? b->offset : 0;
}

double lane_scrollbar_offset_max_get(const lane_scrollbar *b)
{
    return b ? b->offset_max : 0;
}

void lane_scrollbar_wheel(lane_scrollbar *b, int direction)
{
    if (!b) return;
    if (direction == 4)
        lane_scrollbar_set_offset(b, b->offset - b->step, 0);
    else if (direction == 5)
        lane_scrollbar_set_offset(b, b->offset + b->step, 0);
}

static double sb_handle_pos(const lane_scrollbar *b)
{
    double len = b->length;
    double range = len - 2 * b->handle_r - 4;
    if (range <= 0 || b->offset_max <= 0) return b->handle_r + 2;
    double frac = b->offset / b->offset_max;
    return b->handle_r + 2 + frac * range;
}

int lane_scrollbar_press(lane_scrollbar *b, double local_x, double local_y,
                         int button)
{
    if (!b || button != 1 || !lane_scrollbar_is_visible(b)) return 0;
    double pos = b->vertical ? local_y : local_x;
    b->dragging = 1;
    b->drag_base = b->offset;
    b->drag_mouse = pos;
    double hp = sb_handle_pos(b);
    if (fabs(pos - hp) > b->handle_r + 6) {
        double target = pos - b->handle_r - 2;
        double range = b->length - 2 * b->handle_r - 4;
        if (range > 0 && b->offset_max > 0)
            lane_scrollbar_set_offset(b, target / range * b->offset_max, 0);
        b->drag_base = b->offset;
        b->drag_mouse = pos;
    }
    return 1;
}

void lane_scrollbar_motion(lane_scrollbar *b, double local_x, double local_y)
{
    if (!b || !b->dragging) return;
    double pos = b->vertical ? local_y : local_x;
    double range = b->length - 2 * b->handle_r - 4;
    if (range <= 0 || b->offset_max <= 0) return;
    lane_scrollbar_set_offset(b, b->drag_base + (pos - b->drag_mouse)
                                  / range * b->offset_max, 0);
}

void lane_scrollbar_release(lane_scrollbar *b)
{
    if (b) b->dragging = 0;
}

void lane_scrollbar_draw(lane_scrollbar *b, lane_draw *d, double x, double y,
                         double w, double h)
{
    if (!b || !d || !lane_scrollbar_is_visible(b)) return;
    b->length = b->vertical ? h : w;

    double tx, ty, tw, th;
    if (b->vertical) {
        tx = x + (w - b->thickness) / 2;
        ty = y;
        tw = b->thickness;
        th = h;
    } else {
        tx = x;
        ty = y + (h - b->thickness) / 2;
        tw = w;
        th = b->thickness;
    }
    lane_draw_rect(d, tx, ty, tw, th, b->color_track);

    double range = b->length - 2 * b->handle_r - 4;
    double frac = b->offset_max > 0 ? b->offset / b->offset_max : 0;
    if (b->vertical) {
        double hy = y + b->handle_r + 2 + frac * range;
        lane_draw_rect(d, x, hy - b->handle_r, w, b->handle_r * 2,
                       b->color_handle);
    } else {
        double hx = x + b->handle_r + 2 + frac * range;
        lane_draw_rect(d, hx - b->handle_r, y, b->handle_r * 2, h,
                       b->color_handle);
    }
}

static void sv_change_forward(lane_scrollview *v, double offset,
                              double offset_max, double offset_x,
                              double offset_x_max, void *ud)
{
    (void)v; (void)offset_x; (void)offset_x_max;
    lane_scrollbar *b = ud;
    lane_scrollbar_set_offset(b, offset, 1);
    lane_scrollbar_set_offset_max(b, offset_max);
}

static void link_from_bar(lane_scrollbar *b, double offset, void *ud)
{
    (void)ud;
    lane_scrollview_set_offset((lane_scrollview *)b->ud, offset, 0);
}

void lane_scrolllink_bind(lane_scrollview *v, lane_scrollbar *b)
{
    if (!v || !b) return;
    lane_scrollview_set_change_cb(v, sv_change_forward, b);
    b->on_change = link_from_bar;
    b->ud = v;
}
