#include "lane/sidebar.h"

#include <stdlib.h>
#include <string.h>

lane_sidebaritem *lane_sidebaritem_new(const char *id, const char *label,
                                       int header, double indent,
                                       double height)
{
    lane_sidebaritem *si = calloc(1, sizeof *si);
    if (!si) return NULL;
    si->base = lane_widget_new(NULL);
    if (!si->base) { free(si); return NULL; }
    si->base->cud = si;
    si->id = strdup(id ? id : "");
    si->label = strdup(label ? label : "");
    if (!si->id || !si->label) {
        lane_widget_free(si->base);
        free(si->id);
        free(si->label);
        free(si);
        return NULL;
    }
    si->header = header;
    si->indent = indent > 0 ? indent : 0;
    si->height = height > 0 ? height : 30;
    si->base->min_w = 140;
    si->base->max_w = 10000;
    si->base->min_h = si->base->max_h = si->height;
    si->accent = lane_color_rgba(0.36, 0.50, 0.72, 1.0);
    si->bg = lane_color_rgba(0.14, 0.14, 0.16, 1.0);
    si->bg_focus = lane_color_rgba(0.22, 0.24, 0.30, 1.0);
    si->fg = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    si->muted = lane_color_rgba(0.55, 0.55, 0.60, 1.0);
    return si;
}

void lane_sidebaritem_free(lane_sidebaritem *si)
{
    if (!si) return;
    free(si->id);
    free(si->label);
    if (si->base) {
        si->base->destroy = NULL;
        lane_widget_free(si->base);
    }
    free(si);
}

void lane_sidebaritem_set_colors(lane_sidebaritem *si, lane_color accent,
                                 lane_color bg, lane_color bg_focus,
                                 lane_color fg, lane_color muted)
{
    if (!si) return;
    si->accent = accent;
    si->bg = bg;
    si->bg_focus = bg_focus;
    si->fg = fg;
    si->muted = muted;
}

void lane_sidebaritem_set_selected(lane_sidebaritem *si, int v)
{
    if (!si || si->header) return;
    si->selected = v;
}

void lane_sidebaritem_set_hover(lane_sidebaritem *si, int v)
{
    if (si) si->hover = v;
}

const char *lane_sidebaritem_id(const lane_sidebaritem *si)
{
    return si ? si->id : NULL;
}

int lane_sidebaritem_press(lane_sidebaritem *si, double x, double y,
                           int button)
{
    if (!si || si->header || button != 1) return 0;
    (void)x;
    (void)y;
    if (si->on_click) si->on_click(si->base, x, y, si->ud);
    return 1;
}

void lane_sidebaritem_draw(lane_sidebaritem *si, lane_draw *d,
                           double x, double y, double w)
{
    if (!si || !d) return;
    double h = si->height;
    double base_x = x + 14 + si->indent;

    if (si->header) {
        lane_draw_text(d, x + 14, y + (h - 14) / 2, "DejaVu Sans Bold 10",
                       si->muted, si->label);
        return;
    }

    int has_bg = 0;
    lane_color bg = si->bg, fg = si->fg;
    if (si->selected) {
        bg = si->accent;
        fg = si->bg;
        has_bg = 1;
    } else if (si->hover) {
        bg = si->bg_focus;
        has_bg = 1;
    }

    if (has_bg)
        lane_draw_rounded_rect(d, x + 6, y, w - 12, h, 6, bg);

    lane_draw_text(d, base_x, y + (h - 15) / 2, "DejaVu Sans 11",
                   fg, si->label);
}
