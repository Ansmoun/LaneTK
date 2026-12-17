#include "lane/tabsbar.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lane/dataviz.h"
#include "lane/icons.h"

static const char *icon_name_normalized(const char *name)
{
    if (!name || !name[0]) return NULL;
    if (strncmp(name, "tab-", 4) == 0) return name + 4;
    return name;
}

lane_tabsbar *lane_tabsbar_new(int compact)
{
    lane_tabsbar *tb = calloc(1, sizeof *tb);
    if (!tb) return NULL;
    tb->base = lane_widget_new(NULL);
    if (!tb->base) { free(tb); return NULL; }
    tb->base->cud = tb;
    tb->compact = compact;
    if (compact) {
        tb->pad_x = 8;
        tb->pad_y = 2;
        tb->icon_size = 16;
        tb->gap = 2;
        tb->icon_text_gap = 6;
    } else {
        tb->pad_x = 10;
        tb->pad_y = 6;
        tb->icon_size = 22;
        tb->gap = 2;
        tb->icon_text_gap = 2;
    }
    tb->radius = 4;
    snprintf(tb->font, sizeof tb->font, "DejaVu Sans 10");
    tb->active_bg = lane_color_rgba(0xd7 / 255.0, 0x99 / 255.0, 0x21 / 255.0, 1.0);
    tb->active_fg = lane_color_rgba(0, 0, 0, 1.0);
    tb->inactive_bg = lane_color_rgba(0.07, 0.07, 0.07, 1.0);
    tb->inactive_fg = lane_color_rgba(0.55, 0.55, 0.55, 1.0);
    return tb;
}

void lane_tabsbar_free(lane_tabsbar *tb)
{
    if (!tb) return;
    for (int i = 0; i < tb->nitems; i++) {
        free(tb->items[i].id);
        free(tb->items[i].label);
        if (tb->items[i].icon)
            cairo_surface_destroy(tb->items[i].icon);
    }
    free(tb->items);
    free(tb->active_id);
    free(tb->hover_id);
    if (tb->base) {
        tb->base->destroy = NULL;
        lane_widget_free(tb->base);
    }
    free(tb);
}

static lane_tabsbar_item *tabsbar_find(lane_tabsbar *tb, const char *id)
{
    for (int i = 0; i < tb->nitems; i++)
        if (strcmp(tb->items[i].id, id) == 0) return &tb->items[i];
    return NULL;
}

static void tabsbar_item_measure(lane_tabsbar *tb, lane_tabsbar_item *it,
                                 lane_draw *d)
{
    double tw = 0, th = 0;
    lane_draw_text_extent(d, tb->font, it->label, &tw, &th);
    it->text_w = tw;
    it->text_h = th;
    int has_icon = it->icon != NULL;
    if (tb->compact) {
        double iw = has_icon ? tb->icon_size + tb->icon_text_gap : 0;
        it->w = tb->pad_x * 2 + iw + tw;
        it->h = tb->pad_y * 2
            + (th > (has_icon ? tb->icon_size : 0) ? th
                                                   : (has_icon ? tb->icon_size : 0));
    } else {
        double ih = has_icon ? tb->icon_size + tb->icon_text_gap : 0;
        it->w = tb->pad_x * 2
            + (tw > (has_icon ? tb->icon_size : 0) ? tw
                                                   : (has_icon ? tb->icon_size : 0));
        it->h = tb->pad_y * 2 + ih + th;
    }
}

int lane_tabsbar_add(lane_tabsbar *tb, const char *id, const char *label,
                     const char *icon_name, lane_draw *d)
{
    if (!tb || !id || !label || tabsbar_find(tb, id)) return -1;
    if (tb->nitems == tb->cap) {
        int ncap = tb->cap ? tb->cap * 2 : 8;
        lane_tabsbar_item *ni = realloc(tb->items,
                                        (size_t)ncap * sizeof *ni);
        if (!ni) return -1;
        tb->items = ni;
        tb->cap = ncap;
    }
    lane_tabsbar_item *it = &tb->items[tb->nitems];
    memset(it, 0, sizeof *it);
    it->id = strdup(id);
    it->label = strdup(label);
    if (!it->id || !it->label) {
        free(it->id);
        free(it->label);
        return -1;
    }
    const char *norm = icon_name_normalized(icon_name);
    if (norm)
        it->icon = lane_icons_resolve(norm, (int)tb->icon_size);
    tb->nitems++;
    if (d) tabsbar_item_measure(tb, it, d);
    if (!tb->active_id && tb->nitems == 1)
        tb->active_id = strdup(id);
    return 0;
}

int lane_tabsbar_count(const lane_tabsbar *tb)
{
    return tb ? tb->nitems : 0;
}

void lane_tabsbar_set_active(lane_tabsbar *tb, const char *id, lane_draw *d)
{
    if (!tb || !id || !tabsbar_find(tb, id)) return;
    if (tb->active_id && strcmp(tb->active_id, id) == 0) return;
    free(tb->active_id);
    tb->active_id = strdup(id);
    if (tb->on_select) tb->on_select(id, tb->ud);
    (void)d;
}

const char *lane_tabsbar_active(const lane_tabsbar *tb)
{
    return tb ? tb->active_id : NULL;
}

void lane_tabsbar_set_colors(lane_tabsbar *tb, lane_color active_bg,
                             lane_color active_fg, lane_color inactive_bg,
                             lane_color inactive_fg)
{
    if (!tb) return;
    tb->active_bg = active_bg;
    tb->active_fg = active_fg;
    tb->inactive_bg = inactive_bg;
    tb->inactive_fg = inactive_fg;
}

void lane_tabsbar_set_select_cb(lane_tabsbar *tb,
                                lane_tabsbar_select_fn cb, void *ud)
{
    if (!tb) return;
    tb->on_select = cb;
    tb->ud = ud;
}

void lane_tabsbar_layout(lane_tabsbar *tb, double x, double y,
                         double w, double h)
{
    if (!tb) return;
    tb->base->x = x;
    tb->base->y = y;
    tb->base->w = w;
    tb->base->h = h;
    double cx = x;
    for (int i = 0; i < tb->nitems; i++) {
        lane_tabsbar_item *it = &tb->items[i];
        it->x = cx;
        it->y = y;
        cx += it->w + tb->gap;
    }
}

static void tabsbar_draw_item(lane_tabsbar *tb, lane_tabsbar_item *it,
                              lane_draw *d, lane_color bg, lane_color fg)
{
    lane_draw_rounded_rect(d, it->x, it->y, it->w, it->h, tb->radius, bg);

    double icon_w = 0, icon_h = 0;
    if (it->icon) {
        double isz = tb->icon_size;
        if (tb->compact) {
            lane_draw_surface_tinted(d, it->icon,
                                     it->x + tb->pad_x,
                                     it->y + (it->h - isz) / 2,
                                     isz, isz, fg);
            icon_w = isz + tb->icon_text_gap;
        } else {
            lane_draw_surface_tinted(d, it->icon,
                                     it->x + (it->w - isz) / 2,
                                     it->y + tb->pad_y,
                                     isz, isz, fg);
            icon_h = isz + tb->icon_text_gap;
        }
    }

    if (tb->compact)
        lane_draw_text(d, it->x + tb->pad_x + icon_w,
                       it->y + (it->h - it->text_h) / 2,
                       tb->font, fg, it->label);
    else
        lane_draw_text(d, it->x + (it->w - it->text_w) / 2,
                       it->y + tb->pad_y + icon_h,
                       tb->font, fg, it->label);
}

void lane_tabsbar_draw(lane_tabsbar *tb, lane_draw *d)
{
    if (!tb || !d) return;
    for (int i = 0; i < tb->nitems; i++) {
        lane_tabsbar_item *it = &tb->items[i];
        int is_active = tb->active_id && strcmp(it->id, tb->active_id) == 0;
        int is_hover = tb->hover_id && strcmp(it->id, tb->hover_id) == 0;
        if (is_active) {
            tabsbar_draw_item(tb, it, d, tb->active_bg, tb->active_fg);
        } else if (is_hover) {
            lane_color hover_fg = tb->inactive_fg;
            hover_fg.r += 0.2;
            if (hover_fg.r > 1) hover_fg.r = 1;
            hover_fg.g += 0.2;
            if (hover_fg.g > 1) hover_fg.g = 1;
            hover_fg.b += 0.2;
            if (hover_fg.b > 1) hover_fg.b = 1;
            tabsbar_draw_item(tb, it, d, tb->inactive_bg, hover_fg);
        } else {
            tabsbar_draw_item(tb, it, d, tb->inactive_bg,
                              tb->inactive_fg);
        }
    }
}

static lane_tabsbar_item *tabsbar_hit(lane_tabsbar *tb, double x, double y)
{
    for (int i = 0; i < tb->nitems; i++) {
        lane_tabsbar_item *it = &tb->items[i];
        if (x >= it->x && x < it->x + it->w &&
            y >= it->y && y < it->y + it->h)
            return it;
    }
    return NULL;
}

int lane_tabsbar_press(lane_tabsbar *tb, double x, double y, int button)
{
    if (!tb || button != 1) return 0;
    lane_tabsbar_item *it = tabsbar_hit(tb, x, y);
    if (!it) return 0;
    lane_tabsbar_set_active(tb, it->id, NULL);
    return 1;
}

void lane_tabsbar_hover(lane_tabsbar *tb, double x, double y)
{
    if (!tb) return;
    lane_tabsbar_item *it = tabsbar_hit(tb, x, y);
    const char *nid = it ? it->id : NULL;
    if (nid && tb->hover_id && strcmp(nid, tb->hover_id) == 0) return;
    free(tb->hover_id);
    tb->hover_id = nid ? strdup(nid) : NULL;
}

void lane_tabsbar_leave(lane_tabsbar *tb)
{
    if (!tb) return;
    free(tb->hover_id);
    tb->hover_id = NULL;
}
