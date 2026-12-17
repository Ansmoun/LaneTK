#include "lane/popover.h"
#include "lane/log.h"
#include "lane/screens.h"

#include <stdlib.h>
#include <string.h>

#define K_ESCAPE 0xff1bU
#define LANE_POPOVER_DEFAULT_GAP 3

struct lane_popover {
    lane_server *srv;
    lane_win *win;
    lane_popover_close_fn on_close;
    void *ud;
    double radius;
    lane_color bg, border;
    int has_border;
    lane_widget *root;
};

void lane_popover_clamp(int w, int h, int inset, int *x, int *y)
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

static void popover_on_draw(lane_win *win, lane_draw *d, void *ud)
{
    lane_popover *p = ud;
    (void)win;
    lane_draw_clear(d, p->bg);
    if (p->has_border) {
        double r = p->radius > 0.5 ? p->radius - 0.5 : 0;
        lane_draw_rounded_rect_outline(d, 0.5, 0.5, d->w - 1, d->h - 1, r,
                                       p->border, 1.0);
    }
    if (p->root) {
        p->root->w = d->w;
        p->root->h = d->h;
        lane_widget_render(p->root, d);
    }
}

static void popover_on_key(lane_win *win, const lane_key *k, void *ud)
{
    lane_popover *p = ud;
    (void)win;
    if (k->pressed && k->keysym == K_ESCAPE) lane_popover_close(p);
}

static void popover_on_mouse(lane_win *win, double x, double y, int button,
                             int state, void *ud)
{
    lane_popover *p = ud;
    (void)win;
    (void)x;
    (void)y;
    (void)state;
    if (button == 1) lane_popover_close(p);
}

static void popover_on_close(lane_win *win, void *ud)
{
    lane_popover *p = ud;
    (void)win;
    if (p->win == win) p->win = NULL;
    if (p->on_close) {
        lane_popover_close_fn cb = p->on_close;
        void *cbud = p->ud;
        p->on_close = NULL;
        cb(p, cbud);
    }
}

lane_popover *lane_popover_show(lane_server *s, const lane_popover_opts *opts)
{
    if (!s || !opts) return NULL;

    lane_popover *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->srv = s;
    p->on_close = opts->on_close;
    p->ud = opts->ud;
    p->radius = opts->radius > 0 ? opts->radius : 8;
    p->bg = opts->bg;
    if (!opts->bg.r && !opts->bg.g && !opts->bg.b)
        p->bg = lane_color_rgba(0.10, 0.10, 0.12, 1.0);
    p->border = opts->border;
    if (!opts->border.r && !opts->border.g && !opts->border.b)
        p->border = lane_color_rgba(0.30, 0.30, 0.34, 1.0);
    p->has_border = opts->has_border != 0;
    p->root = opts->root;

    int w = opts->width > 0 ? opts->width : 240;
    int h = opts->height > 0 ? opts->height : 120;
    int inset = opts->edge_inset > 0 ? opts->edge_inset : 0;
    int x = opts->x, y = opts->y;

    if (opts->has_anchor) {
        const char *side = opts->side && *opts->side ? opts->side : "above";
        int gap = opts->gap > 0 ? opts->gap : LANE_POPOVER_DEFAULT_GAP;
        x = opts->anchor_x + (opts->anchor_w - w) / 2;
        if (strcmp(side, "above") == 0)
            y = opts->anchor_y - h - gap;
        else
            y = opts->anchor_y + opts->anchor_h + gap;
    }
    lane_popover_clamp(w, h, inset, &x, &y);

    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_MENU;
    wo.override_redirect = 1;
    wo.x = x;
    wo.y = y;
    wo.w = w;
    wo.h = h;
    wo.title = "popover";
    wo.disable_q_close = 1;
    wo.on_draw = popover_on_draw;
    wo.on_key = popover_on_key;
    wo.on_mouse = popover_on_mouse;
    wo.on_close = popover_on_close;
    wo.ud = p;
    p->win = lane_win_new(s, &wo);
    if (!p->win) {
        free(p);
        return NULL;
    }
    /* Bounding e input redondeados: los clicks en las esquinas
     * cortadas pasan a la ventana de abajo (mismo truco del Lua). */
    lane_win_shape_rounded(p->win, p->radius, 2);
    if (p->root) {
        p->root->w = w;
        p->root->h = h;
    }
    lane_win_damage_all(p->win);
    lane_win_draw(p->win);
    return p;
}

void lane_popover_close(lane_popover *p)
{
    if (!p) return;
    if (p->win && !lane_win_is_destroyed(p->win)) {
        lane_win *w = p->win;
        p->win = NULL;
        lane_win_close(w, "popover cerrado");
        return;
    }
    if (p->on_close) {
        lane_popover_close_fn cb = p->on_close;
        void *cbud = p->ud;
        p->on_close = NULL;
        cb(p, cbud);
    }
}

int lane_popover_visible(const lane_popover *p)
{
    return p && p->win && !lane_win_is_destroyed(p->win);
}

void lane_popover_free(lane_popover *p)
{
    if (!p) return;
    lane_popover_close(p);
    free(p);
}

lane_win *lane_popover_window(const lane_popover *p)
{
    return p ? p->win : NULL;
}
