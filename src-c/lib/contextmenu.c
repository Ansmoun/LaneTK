#include "lane/contextmenu.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cm_inside(const lane_contextmenu *cm, double gx, double gy)
{
    return gx >= cm->x && gx < cm->x + cm->w &&
           gy >= cm->y && gy < cm->y + cm->h;
}

static int cm_index_at(const lane_contextmenu *cm, double rel_y)
{
    double y = cm->pad_y;
    for (int i = 0; i < cm->items->nitems; i++) {
        lane_mt_item *it = &cm->items->items[i];
        if (it->sep) {
            y += 1.0;
        } else if (!it->header) {
            if (rel_y >= y && rel_y < y + cm->item_h) return i;
            y += cm->item_h;
        } else {
            y += cm->item_h;
        }
    }
    return -1;
}

static double cm_item_y(const lane_contextmenu *cm, int idx)
{
    double y = cm->pad_y;
    for (int i = 0; i < cm->items->nitems && i < idx; i++)
        y += cm->items->items[i].sep ? 1.0 : cm->item_h;
    return y;
}

lane_contextmenu *lane_contextmenu_new(void)
{
    lane_contextmenu *cm = calloc(1, sizeof *cm);
    if (!cm) return NULL;
    cm->item_h = 26;
    cm->pad_x = 14;
    cm->pad_y = 6;
    cm->min_w = 180;
    snprintf(cm->font, sizeof cm->font, "DejaVu Sans 10");
    cm->bg = lane_color_rgba(0.10, 0.10, 0.12, 1.0);
    cm->fg = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    cm->muted = lane_color_rgba(0.45, 0.45, 0.50, 1.0);
    cm->accent = lane_color_rgba(0.90, 0.71, 0.31, 1.0);
    cm->separator = lane_color_rgba(0.30, 0.30, 0.30, 1.0);
    cm->hover_idx = -1;
    return cm;
}

void lane_contextmenu_free(lane_contextmenu *cm)
{
    if (!cm) return;
    lane_mt_menu_free(cm->items);
    lane_contextmenu_free(cm->submenu);
    free(cm);
}

void lane_contextmenu_set_style(lane_contextmenu *cm, const char *font,
                                double item_h, double pad_x, double pad_y,
                                double min_w)
{
    if (!cm) return;
    if (font) snprintf(cm->font, sizeof cm->font, "%s", font);
    if (item_h > 0) cm->item_h = item_h;
    if (pad_x > 0) cm->pad_x = pad_x;
    if (pad_y > 0) cm->pad_y = pad_y;
    if (min_w > 0) cm->min_w = min_w;
}

void lane_contextmenu_set_colors(lane_contextmenu *cm, lane_color bg,
                                 lane_color fg, lane_color muted,
                                 lane_color accent, lane_color separator)
{
    if (!cm) return;
    cm->bg = bg;
    cm->fg = fg;
    cm->muted = muted;
    cm->accent = accent;
    cm->separator = separator;
}

void lane_contextmenu_set_action_cb(lane_contextmenu *cm,
                                    void (*cb)(int id, void *ud), void *ud)
{
    if (!cm) return;
    cm->on_action = cb;
    cm->ud = ud;
}

void lane_contextmenu_set_close_cb(lane_contextmenu *cm,
                                   void (*cb)(void *cud), void *cud)
{
    if (!cm) return;
    cm->on_close = cb;
    cm->cud = cud;
}

void lane_contextmenu_set_click_outside_cb(lane_contextmenu *cm,
                                           void (*cb)(double gx, double gy,
                                                      int button, void *o_ud),
                                           void *o_ud)
{
    if (!cm) return;
    cm->on_click_outside = cb;
    cm->o_ud = o_ud;
}

static void cm_submenu_free(lane_contextmenu *cm)
{
    if (cm->submenu) {
        lane_contextmenu_free(cm->submenu);
        cm->submenu = NULL;
        cm->submenu_idx = -1;
    }
}

void lane_contextmenu_close(lane_contextmenu *cm)
{
    if (!cm || !cm->open) return;
    cm->pending_close = 0;
    cm->pending_action = -1;
    cm->hover_idx = -1;
    cm_submenu_free(cm);
    lane_mt_menu_free(cm->items);
    cm->items = NULL;
    cm->open = 0;
    if (!cm->is_submenu && cm->on_close) cm->on_close(cm->cud);
}

int lane_contextmenu_is_open(const lane_contextmenu *cm)
{
    return cm ? cm->open : 0;
}

void lane_contextmenu_geometry(const lane_contextmenu *cm, double *x,
                               double *y, double *w, double *h)
{
    if (!cm) return;
    if (x) *x = cm->x;
    if (y) *y = cm->y;
    if (w) *w = cm->w;
    if (h) *h = cm->h;
}

void lane_contextmenu_show(lane_contextmenu *cm, lane_draw *d, double x,
                           double y, lane_mt_menu *items, double parent_w,
                           double parent_h)
{
    if (!cm || !items) {
        lane_mt_menu_free(items);
        return;
    }
    lane_contextmenu_close(cm);

    cm->items = items;
    cm->pending_close = 0;
    cm->pending_action = -1;
    cm->hover_idx = -1;

    double max_w = 0;
    for (int i = 0; i < items->nitems; i++) {
        lane_mt_item *it = &items->items[i];
        if (!it->label) continue;
        double tw = 0, th = 0;
        lane_draw_text_extent(d, cm->font, it->label, &tw, &th);
        if (tw > max_w) max_w = tw;
    }
    cm->w = max_w + cm->pad_x * 2 + 20;
    if (cm->w < cm->min_w) cm->w = cm->min_w;
    cm->h = cm->pad_y * 2;
    for (int i = 0; i < items->nitems; i++)
        cm->h += items->items[i].sep ? 1.0 : cm->item_h;

    double px = x, py = y;
    if (px + cm->w > parent_w - 4) px = parent_w - cm->w - 4;
    if (py + cm->h > parent_h - 4) py = parent_h - cm->h - 4;
    if (px < 4) px = 4;
    if (py < 4) py = 4;
    cm->x = px;
    cm->y = py;
    cm->d = d;
    cm->parent_w = parent_w;
    cm->parent_h = parent_h;
    cm->open = 1;
}

static void cm_open_submenu_for(lane_contextmenu *cm, int idx)
{
    cm_submenu_free(cm);
    lane_mt_item *it = &cm->items->items[idx];
    if (!it->submenu) return;

    double gx = cm->x + cm->w - 2;
    double gy = cm->y + cm_item_y(cm, idx) - cm->pad_y;
    if (gy < 4) gy = 4;

    lane_contextmenu *sub = lane_contextmenu_new();
    if (!sub) return;
    sub->is_submenu = 1;
    sub->item_h = cm->item_h;
    sub->pad_x = cm->pad_x;
    sub->pad_y = cm->pad_y;
    sub->min_w = cm->min_w;
    snprintf(sub->font, sizeof sub->font, "%s", cm->font);
    sub->bg = cm->bg;
    sub->fg = cm->fg;
    sub->muted = cm->muted;
    sub->accent = cm->accent;
    sub->separator = cm->separator;
    sub->parent = cm;
    sub->on_click_outside = cm->on_click_outside;
    sub->o_ud = cm->o_ud;
    lane_mt_menu *sub_items = it->submenu;
    it->submenu = NULL;
    lane_contextmenu_show(sub, cm->d, gx, gy, sub_items, cm->parent_w,
                          cm->parent_h);
    cm->submenu = sub;
    cm->submenu_idx = idx;
}

void lane_contextmenu_mouse_move(lane_contextmenu *cm, double gx,
                                 double gy)
{
    if (!cm || !cm->open) return;

    if (cm->submenu && cm_inside(cm->submenu, gx, gy)) {
        lane_contextmenu_mouse_move(cm->submenu, gx, gy);
        return;
    }

    if (!cm_inside(cm, gx, gy)) {
        if (cm->hover_idx != -1) cm->hover_idx = -1;
        return;
    }

    int nh = cm_index_at(cm, gy - cm->y);
    if (nh >= 0) {
        lane_mt_item *it = &cm->items->items[nh];
        if (it->sep || it->header || !it->enabled) nh = -1;
    }
    if (nh != cm->hover_idx) cm->hover_idx = nh;

    if (nh != cm->submenu_idx) {
        if (nh >= 0 && cm->items->items[nh].submenu)
            cm_open_submenu_for(cm, nh);
        else
            cm_submenu_free(cm);
    }
}

void lane_contextmenu_press(lane_contextmenu *cm, double gx, double gy,
                            int button)
{
    if (!cm || !cm->open) return;

    if (cm->submenu && cm_inside(cm->submenu, gx, gy)) {
        lane_contextmenu_press(cm->submenu, gx, gy, button);
        return;
    }

    if (!cm_inside(cm, gx, gy)) {
        cm->pending_close = 1;
        if (cm->on_click_outside)
            cm->on_click_outside(gx, gy, button, cm->o_ud);
        return;
    }

    if (button != 1) return;
    cm->pending_action = cm_index_at(cm, gy - cm->y);
}

void lane_contextmenu_release(lane_contextmenu *cm, double gx, double gy,
                              int button)
{
    if (!cm || !cm->open) return;

    if (cm->submenu && cm_inside(cm->submenu, gx, gy)) {
        lane_contextmenu_release(cm->submenu, gx, gy, button);
        return;
    }

    if (cm->pending_close) {
        cm->pending_close = 0;
        lane_contextmenu_close(cm);
        return;
    }

    if (button != 1) return;

    int pending = cm->pending_action;
    cm->pending_action = -1;
    if (pending < 0) return;

    int idx = cm_inside(cm, gx, gy) ? cm_index_at(cm, gy - cm->y) : -1;
    if (idx != pending) return;

    lane_mt_item *it = &cm->items->items[idx];
    if (!it->enabled || it->submenu) return;

    int id = it->id;
    lane_contextmenu *root = cm;
    while (root->parent) root = root->parent;
    void (*cb)(int, void *) = root->on_action;
    void *ud = root->ud;
    lane_contextmenu_close(root);
    if (cb) cb(id, ud);
}

int lane_contextmenu_key(lane_contextmenu *cm, const char *keyname)
{
    if (!cm || !cm->open || !keyname) return 0;
    if (strcmp(keyname, "Escape") == 0) {
        lane_contextmenu_close(cm);
        return 1;
    }
    return 0;
}

static void cm_draw_upper(const lane_contextmenu *cm, lane_mt_item *it,
                          lane_draw *d, double x, double y)
{
    char buf[128];
    size_t n = strlen(it->label);
    if (n >= sizeof buf) n = sizeof buf - 1;
    for (size_t i = 0; i < n; i++)
        buf[i] = (char)toupper((unsigned char)it->label[i]);
    buf[n] = '\0';
    lane_draw_text(d, x, y, cm->font, cm->muted, buf);
}

void lane_contextmenu_draw(lane_contextmenu *cm, lane_draw *d)
{
    if (!cm || !cm->open || !d) return;

    lane_draw_rect(d, cm->x, cm->y, cm->w, cm->h, cm->bg);
    lane_draw_rect_outline(d, cm->x + 0.5, cm->y + 0.5, cm->w - 1,
                           cm->h - 1, cm->separator, 1.0);

    double y = cm->y + cm->pad_y;
    for (int i = 0; i < cm->items->nitems; i++) {
        lane_mt_item *it = &cm->items->items[i];
        if (it->sep) {
            lane_draw_rect(d, cm->x + cm->pad_x, y,
                           cm->w - cm->pad_x * 2, 1.0, cm->separator);
            y += 1.0;
            continue;
        }
        if (it->header) {
            double tw = 0, th = 0;
            lane_draw_text_extent(d, cm->font, it->label, &tw, &th);
            cm_draw_upper(cm, it, d, cm->x + cm->pad_x,
                          y + (cm->item_h - th) / 2);
            y += cm->item_h;
            continue;
        }

        int is_hover = cm->hover_idx == i;
        if (is_hover && it->enabled) {
            lane_color hl = cm->accent;
            hl.a = 0.25;
            lane_draw_rect(d, cm->x + 4, y, cm->w - 8, cm->item_h, hl);
        }

        lane_color color = it->has_color ? it->color : cm->fg;
        if (!it->enabled) color = cm->muted;
        double tw = 0, th = 0;
        lane_draw_text_extent(d, cm->font, it->label, &tw, &th);
        double ty = y + (cm->item_h - th) / 2;
        lane_draw_text(d, cm->x + cm->pad_x, ty, cm->font, color,
                       it->label);

        if (it->submenu) {
            double chw = 0, chh = 0;
            lane_draw_text_extent(d, cm->font, "\xe2\x96\xb8", &chw, &chh);
            double cx = cm->x + cm->w - cm->pad_x / 2 - chw;
            lane_color cc = is_hover ? cm->accent : cm->muted;
            lane_draw_text(d, cx, ty, cm->font, cc, "\xe2\x96\xb8");
        }
        y += cm->item_h;
    }

    lane_contextmenu_draw(cm->submenu, d);
}
