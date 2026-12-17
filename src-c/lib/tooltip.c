#include "lane/tooltip.h"
#include "lane/log.h"
#include "lane/screens.h"
#include "lane/window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LANE_TT_PAD_X 8.0
#define LANE_TT_PAD_Y 5.0
#define LANE_TT_DEFAULT_MAX_W 320

struct lane_tooltip {
    lane_server *srv;
    lane_win *win;
    char font_desc[64];
    lane_color bg, fg, border;
    double radius;
    int max_w;
    char *text;
};

void lane_tooltip_clamp(int w, int h, int inset, int *x, int *y)
{
    if (!x || !y) return;
    lane_screen screens[16];
    int n = lane_screens_list(screens, 16);
    if (n <= 0) {
        if (*x < 0) *x = 0;
        if (*y < 0) *y = 0;
        return;
    }
    int minx = screens[0].x, miny = screens[0].y;
    int maxx = screens[0].x + screens[0].w;
    int maxy = screens[0].y + screens[0].h;
    for (int i = 1; i < n; i++) {
        if (screens[i].x < minx) minx = screens[i].x;
        if (screens[i].y < miny) miny = screens[i].y;
        if (screens[i].x + screens[i].w > maxx)
            maxx = screens[i].x + screens[i].w;
        if (screens[i].y + screens[i].h > maxy)
            maxy = screens[i].y + screens[i].h;
    }
    if (*x < minx + inset) *x = minx + inset;
    if (*y < miny + inset) *y = miny + inset;
    if (*x + w > maxx - inset) *x = maxx - w - inset;
    if (*y + h > maxy - inset) *y = maxy - h - inset;
    if (*x < minx) *x = minx;
    if (*y < miny) *y = miny;
}

lane_tooltip *lane_tooltip_new(lane_server *s)
{
    lane_tooltip *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->srv = s;
    t->win = NULL;
    t->text = NULL;
    snprintf(t->font_desc, sizeof t->font_desc, "DejaVu Sans 9");
    t->bg = lane_color_rgba(0.13, 0.13, 0.16, 1.0);
    t->fg = lane_color_rgba(0.92, 0.92, 0.94, 1.0);
    t->border = lane_color_rgba(0.35, 0.35, 0.42, 1.0);
    t->radius = 6.0;
    t->max_w = LANE_TT_DEFAULT_MAX_W;
    return t;
}

void lane_tooltip_free(lane_tooltip *t)
{
    if (!t) return;
    lane_tooltip_close(t);
    free(t->text);
    free(t);
}

void lane_tooltip_set_font(lane_tooltip *t, const char *font_desc)
{
    if (!t || !font_desc || !*font_desc) return;
    snprintf(t->font_desc, sizeof t->font_desc, "%s", font_desc);
}

void lane_tooltip_set_colors(lane_tooltip *t, lane_color bg, lane_color fg,
                             lane_color border)
{
    if (!t) return;
    t->bg = bg;
    t->fg = fg;
    t->border = border;
}

void lane_tooltip_set_radius(lane_tooltip *t, double radius)
{
    if (!t) return;
    t->radius = radius > 0 ? radius : 0;
}

void lane_tooltip_set_max_width(lane_tooltip *t, int max_w)
{
    if (!t) return;
    t->max_w = max_w > 40 ? max_w : 40;
}

static void tt_on_draw(lane_win *win, lane_draw *d, void *ud)
{
    lane_tooltip *t = ud;
    (void)win;
    lane_draw_clear(d, t->bg);
    lane_draw_rounded_rect_outline(d, 0.5, 0.5, d->w - 1, d->h - 1,
                                   t->radius > 0.5 ? t->radius - 0.5 : 0,
                                   t->border, 1.0);
    lane_draw_text(d, LANE_TT_PAD_X, LANE_TT_PAD_Y, t->font_desc, t->fg,
                   t->text ? t->text : "");
}

void lane_tooltip_show(lane_tooltip *t, const char *text, int x, int y)
{
    if (!t || !t->srv || !text || !*text) return;
    lane_tooltip_close(t);

    free(t->text);
    t->text = strdup(text);
    if (!t->text) return;

    lane_draw m;
    double tw = 0, th = 0;
    if (lane_draw_init_image(&m, 8, 8) == 0) {
        lane_draw_text_extent(&m, t->font_desc, text, &tw, &th);
        lane_draw_finish(&m);
    }
    if (tw > t->max_w) tw = t->max_w;
    int w = (int)tw + (int)(2 * LANE_TT_PAD_X) + 2;
    int h = (int)th + (int)(2 * LANE_TT_PAD_Y) + 2;
    if (w < 24) w = 24;
    if (h < 16) h = 16;

    lane_tooltip_clamp(w, h, 4, &x, &y);

    lane_win_opts opts;
    memset(&opts, 0, sizeof opts);
    opts.kind = LANE_WIN_MENU;
    opts.override_redirect = 1;
    opts.x = x;
    opts.y = y;
    opts.w = w;
    opts.h = h;
    opts.title = "tooltip";
    opts.disable_q_close = 1;
    opts.on_draw = tt_on_draw;
    opts.ud = t;
    t->win = lane_win_new(t->srv, &opts);
    if (!t->win) return;
    lane_win_shape_rounded(t->win, t->radius, 1);
    lane_win_draw(t->win);
}

void lane_tooltip_close(lane_tooltip *t)
{
    if (!t || !t->win) return;
    lane_win *w = t->win;
    t->win = NULL;
    if (!lane_win_is_destroyed(w)) lane_win_close(w, "tooltip cerrado");
}

int lane_tooltip_visible(const lane_tooltip *t)
{
    return t && t->win && !lane_win_is_destroyed(t->win);
}
