#include "lane/popup.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void lane_menu_init(lane_menu *m, const char *font_desc)
{
    memset(m, 0, sizeof *m);
    snprintf(m->font_desc, sizeof m->font_desc, "%s",
             font_desc ? font_desc : "DejaVu Sans 11");
    m->selected = -1;
    m->bg = lane_color_rgba(0.09, 0.10, 0.13, 0.98);
    m->fg = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    m->sel_bg = lane_color_rgba(0.42, 0.62, 0.86, 1.0);
    m->sel_fg = lane_color_rgba(0.05, 0.05, 0.07, 1.0);
    m->border = lane_color_rgba(0.30, 0.32, 0.38, 1.0);
}

void lane_menu_free(lane_menu *m)
{
    lane_menu_clear(m);
    free(m->items);
    m->items = NULL;
    m->cap = 0;
}

void lane_menu_clear(lane_menu *m)
{
    for (int i = 0; i < m->nitems; i++) {
        free(m->items[i].label);
        free(m->items[i].accel);
    }
    m->nitems = 0;
    m->selected = -1;
}

void lane_menu_free_deep(lane_menu *m)
{
    for (int i = 0; i < m->nitems; i++) {
        if (m->items[i].submenu) {
            lane_menu_free_deep(m->items[i].submenu);
            free(m->items[i].submenu);
            m->items[i].submenu = NULL;
        }
    }
    lane_menu_free(m);
}

int lane_menu_add_submenu(lane_menu *m, const char *label, lane_menu *sub)
{
    if (lane_menu_add(m, label, NULL, 0, 1) != 0) return -1;
    m->items[m->nitems - 1].submenu = sub;
    return 0;
}

lane_menu *lane_menu_item_submenu(const lane_menu *m, int idx)
{
    if (!m || idx < 0 || idx >= m->nitems) return NULL;
    return m->items[idx].submenu;
}

int lane_menu_has_submenu(const lane_menu *m, int idx)
{
    return lane_menu_item_submenu(m, idx) != NULL;
}

int lane_menu_add(lane_menu *m, const char *label, const char *accel,
                  int id, int enabled)
{
    if (m->nitems == m->cap) {
        int ncap = m->cap ? m->cap * 2 : 8;
        lane_menu_item *ni = realloc(m->items, (size_t)ncap * sizeof *ni);
        if (!ni) return -1;
        m->items = ni;
        m->cap = ncap;
    }
    lane_menu_item *it = &m->items[m->nitems];
    it->label = strdup(label ? label : "");
    it->accel = accel ? strdup(accel) : NULL;
    if (!it->label || (accel && !it->accel)) {
        free(it->label);
        free(it->accel);
        return -1;
    }
    it->id = id;
    it->enabled = enabled;
    it->submenu = NULL;
    m->nitems++;
    return 0;
}

int lane_menu_count(const lane_menu *m)
{
    return m->nitems;
}

int lane_menu_selected_id(const lane_menu *m)
{
    if (m->selected < 0 || m->selected >= m->nitems) return -1;
    return m->items[m->selected].enabled ? m->items[m->selected].id : -1;
}

void lane_menu_move(lane_menu *m, int delta)
{
    if (m->nitems == 0) return;
    if (m->selected < 0) {
        m->selected = 0;
        return;
    }
    int s = m->selected + delta;
    if (s < 0) s = 0;
    if (s >= m->nitems) s = m->nitems - 1;
    m->selected = s;
}

void lane_menu_select_at(lane_menu *m, int index)
{
    if (index >= 0 && index < m->nitems) m->selected = index;
}

int lane_menu_item_at(const lane_menu *m, double rel_y, double item_h)
{
    if (item_h <= 0 || rel_y < 0) return -1;
    int idx = (int)(rel_y / item_h);
    if (idx >= m->nitems) return -1;
    return idx;
}

void lane_menu_layout(const lane_menu *m, lane_draw *d,
                      double item_h, double *out_w, double *out_h)
{
    double wmax = 0;
    for (int i = 0; i < m->nitems; i++) {
        double w = 0;
        lane_draw_text_width(d, m->font_desc, m->items[i].label, &w);
        if (m->items[i].accel) {
            double wa = 0;
            lane_draw_text_width(d, m->font_desc, m->items[i].accel, &wa);
            w += wa + 40;
        }
        if (w > wmax) wmax = w;
    }
    if (out_w) *out_w = wmax + 24;
    if (out_h) *out_h = (double)m->nitems * item_h + 8;
}

void lane_menu_draw(lane_menu *m, lane_draw *d,
                    double x, double y, double w, double item_h)
{
    double h = (double)m->nitems * item_h + 8;
    lane_draw_rect(d, x, y, w, h, m->bg);
    lane_draw_rect_outline(d, x, y, w, h, m->border, 1.0);

    for (int i = 0; i < m->nitems; i++) {
        double iy = y + 4 + (double)i * item_h;
        if (i == m->selected) {
            lane_draw_rect(d, x + 2, iy, w - 4, item_h, m->sel_bg);
            lane_draw_text(d, x + 12, iy + (item_h - 14) / 2, m->font_desc,
                           m->sel_fg, m->items[i].label);
        } else {
            lane_draw_text(d, x + 12, iy + (item_h - 14) / 2, m->font_desc,
                           m->items[i].enabled ? m->fg
                           : lane_color_rgba(0.5, 0.5, 0.5, 1.0),
                           m->items[i].label);
        }
        if (m->items[i].accel) {
            double wa = 0;
            lane_draw_text_width(d, m->font_desc, m->items[i].accel, &wa);
            lane_draw_text(d, x + w - wa - 12, iy + (item_h - 14) / 2,
                           m->font_desc,
                           i == m->selected ? m->sel_fg : m->fg,
                           m->items[i].accel);
        }
    }
}

void lane_tooltip_draw(lane_draw *d, const char *font_desc,
                       double x, double y, const char *text,
                       lane_color bg, lane_color fg, lane_color border)
{
    double tw = 0, th = 0;
    lane_draw_text_extent(d, font_desc, text, &tw, &th);
    double w = tw + 16, h = th + 10;
    lane_draw_rect(d, x, y, w, h, bg);
    lane_draw_rect_outline(d, x, y, w, h, border, 1.0);
    lane_draw_text(d, x + 8, y + 5, font_desc, fg, text);
}
