/* lane/osd — OSD global de volumen/brillo (B7). */

#include "lane/osd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct lane_osd {
    lane_server *srv;
    lane_osd_cfg cfg;
    lane_win *win;
    int pct;
    char label[96];
    int closing;
};

static void osd_hide(lane_osd *o)
{
    if (!o->win || o->closing) return;
    lane_win *w = o->win;
    o->win = NULL;
    o->closing = 1;
    lane_win_close(w, "osd timeout");
    o->closing = 0;
}

static void osd_on_close(lane_win *win, void *ud)
{
    (void)win;
    lane_osd *o = ud;
    o->win = NULL;
}

static void osd_on_draw(lane_win *win, lane_draw *d, void *ud)
{
    (void)win;
    lane_osd *o = ud;
    int W = 0, H = 0;
    lane_win_geometry(o->win, NULL, NULL, &W, &H);
    if (W <= 0 || H <= 0) return;

    lane_draw_clear(d, lane_color_rgba(0, 0, 0, 0));
    lane_draw_rounded_rect(d, 0, 0, (double)W, (double)H, 12.0, o->cfg.bg);

    const double pad = 16.0;
    double bar_y = (double)H - 22.0;
    double bar_h = 8.0;
    double bar_w = (double)W - 2 * pad;
    lane_draw_rounded_rect(d, pad, bar_y, bar_w, bar_h, 4.0, o->cfg.track);

    double fill = bar_w * (double)o->pct / 100.0;
    if (fill > 2.0)
        lane_draw_rounded_rect(d, pad, bar_y, fill, bar_h, 4.0,
                               o->cfg.accent);

    if (o->label[0]) {
        char buf[160];
        snprintf(buf, sizeof buf, "%s  %d%%", o->label, o->pct);
        double tw = 0;
        lane_draw_text_width(d, o->cfg.font, buf, &tw);
        lane_draw_text(d, ((double)W - tw) / 2.0, 14.0, o->cfg.font,
                       o->cfg.fg, buf);
    } else {
        char buf[32];
        snprintf(buf, sizeof buf, "%d%%", o->pct);
        double tw = 0;
        lane_draw_text_width(d, o->cfg.font, buf, &tw);
        lane_draw_text(d, ((double)W - tw) / 2.0, 14.0, o->cfg.font,
                       o->cfg.fg, buf);
    }
}

static void osd_timeout(lane_server *s, void *ud)
{
    (void)s;
    lane_osd *o = ud;
    osd_hide(o);
}

lane_osd *lane_osd_open(lane_server *s, const lane_osd_cfg *cfg)
{
    if (!s) return NULL;
    lane_osd *o = calloc(1, sizeof *o);
    if (!o) return NULL;
    o->srv = s;
    o->pct = -1;
    if (cfg) o->cfg = *cfg;
    if (o->cfg.w <= 0) o->cfg.w = 320;
    if (o->cfg.h <= 0) o->cfg.h = 56;
    if (o->cfg.timeout_ms <= 0) o->cfg.timeout_ms = 1200;
    if (!o->cfg.font) o->cfg.font = "DejaVu Sans 11";
    if (o->cfg.bottom_margin <= 0) o->cfg.bottom_margin = 48;
    return o;
}

void lane_osd_free(lane_osd *o)
{
    if (!o) return;
    if (o->win && !o->closing) {
        o->closing = 1;
        lane_win_close(o->win, "osd liberado");
        o->win = NULL;
        o->closing = 0;
    }
    free(o);
}

int lane_osd_show(lane_osd *o, int pct, const char *label)
{
    if (!o || !o->srv) return -1;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    o->pct = pct;
    snprintf(o->label, sizeof o->label, "%s",
             label ? label : "");

    if (o->win && !lane_win_is_destroyed(o->win))
        lane_win_close(o->win, "osd re-show");
    o->win = NULL;

    xcb_screen_t *scr = lane_server_screen(o->srv);
    int sw = scr ? (int)scr->width_in_pixels : 800;
    int sh = scr ? (int)scr->height_in_pixels : 600;

    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_DIALOG;
    wo.override_redirect = 1;
    wo.x = (sw - o->cfg.w) / 2;
    wo.y = sh - o->cfg.h - o->cfg.bottom_margin;
    wo.w = o->cfg.w;
    wo.h = o->cfg.h;
    wo.title = "lane-osd";
    wo.app_name = "lane";
    wo.class_name = "lane-osd";
    wo.on_draw = osd_on_draw;
    wo.on_close = osd_on_close;
    wo.ud = o;
    lane_win *w = lane_win_new(o->srv, &wo);
    if (!w) return -1;
    o->win = w;
    lane_win_shape_rounded(w, 12.0, 1);
    lane_win_damage_all(w);
    lane_win_draw(w);

    lane_server_add_timer(o->srv, o->cfg.timeout_ms, 1, osd_timeout, o);
    return 0;
}

int lane_osd_visible(const lane_osd *o)
{
    return o && o->win && !lane_win_is_destroyed(o->win);
}

lane_win *lane_osd_window(const lane_osd *o)
{
    return o ? o->win : NULL;
}

int lane_osd_pct(const lane_osd *o)
{
    return o ? o->pct : -1;
}
