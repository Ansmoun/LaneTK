/* lane/lock — bloqueo de pantalla (B4). */

#include "lane/lock.h"

#include "lane/entry.h"

#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define LOCK_KEY_RETURN 0xff0du
#define LOCK_KEY_ESCAPE 0xff1bu
#define LOCK_KEY_BACKSPACE 0xff08u

struct lane_lock {
    lane_server *srv;
    lane_win *win;
    lane_entry *entry;
    lane_lock_cfg cfg;
    char user[96];
    char msg[128];
    int attempts;
    int closing;
};

static void lock_on_close(lane_win *win, void *ud)
{
    (void)win;
    lane_lock *l = ud;
    l->win = NULL;
}

static void lock_draw(lane_win *win, lane_draw *d, void *ud)
{
    (void)win;
    lane_lock *l = ud;
    int W = 0, H = 0;
    lane_win_geometry(l->win, NULL, NULL, &W, &H);
    if (W <= 0 || H <= 0) return;

    lane_draw_clear(d, l->cfg.bg);

    /* caja central */
    double bw = 360.0, bh = 150.0;
    double bx = ((double)W - bw) / 2.0;
    double by = ((double)H - bh) / 2.0;
    lane_draw_rounded_rect(d, bx, by, bw, bh, 14.0, l->cfg.fg);
    lane_draw_text(d, bx + 20.0, by + 24.0, l->cfg.font, l->cfg.bg, l->user);
    lane_draw_text(d, bx + 20.0, by + 48.0, l->cfg.font, l->cfg.muted,
                   l->cfg.hint);

    lane_entry_set_colors(l->entry, l->cfg.bg, l->cfg.accent, l->cfg.fg,
                          l->cfg.fg);
    lane_entry_draw(l->entry, d, bx + 20.0, by + 64.0, bw - 40.0, 34.0, 1);

    if (l->msg[0])
        lane_draw_text(d, bx + 20.0, by + 122.0, l->cfg.font, l->cfg.error,
                       l->msg);
}

static void lock_verify(lane_lock *l)
{
    const char *pass = lane_entry_text(l->entry);
    int rv = l->cfg.verify ? l->cfg.verify(l->user, pass, l->cfg.verify_ud) : -1;
    int ok = rv == 1;
    if (ok) {
        l->closing = 1;
        lane_lock_unlock_fn cb = l->cfg.on_unlock;
        void *ud = l->cfg.ud;
        if (l->win) {
            lane_win *w = l->win;
            l->win = NULL;
            lane_win_close(w, "lock desbloqueado");
        }
        l->closing = 0;
        if (cb) cb(l, ud);
    } else {
        l->attempts++;
        snprintf(l->msg, sizeof l->msg, "%s",
                 "Contraseña incorrecta");
        lane_entry_set_text(l->entry, "");
        lane_win_damage_all(l->win);
    }
}

void lane_lock_key(lane_lock *l, uint32_t keysym, const char *text)
{
    if (!l || !l->win || l->closing) return;
    if (keysym == LOCK_KEY_RETURN) {
        lock_verify(l);
        return;
    }
    if (keysym == LOCK_KEY_ESCAPE) {
        lane_entry_set_text(l->entry, "");
        l->msg[0] = 0;
        lane_win_damage_all(l->win);
        return;
    }
    if (keysym == LOCK_KEY_BACKSPACE) {
        lane_entry_key(l->entry, keysym, 0);
        l->msg[0] = 0;
        lane_win_damage_all(l->win);
        return;
    }
    if (text && text[0] >= 0x20 && text[0] < 0x7f) {
        lane_entry_key(l->entry, keysym, (uint32_t)text[0]);
        lane_win_damage_all(l->win);
    }
}

static void lock_on_key(lane_win *win, const lane_key *k, void *ud)
{
    (void)win;
    lane_lock *l = ud;
    lane_lock_key(l, k->keysym, k->text);
}

lane_lock *lane_lock_show(lane_server *s, const lane_lock_cfg *cfg)
{
    if (!s || !cfg || !cfg->verify) return NULL;
    lane_lock *l = calloc(1, sizeof *l);
    if (!l) return NULL;
    l->srv = s;
    l->cfg = *cfg;

    if (cfg->user && *cfg->user) {
        snprintf(l->user, sizeof l->user, "%s", cfg->user);
    } else {
        struct passwd *pw = getpwuid(getuid());
        snprintf(l->user, sizeof l->user, "%s", pw ? pw->pw_name : "user");
    }

    l->entry = lane_entry_new(cfg->font ? cfg->font : "DejaVu Sans 11");
    if (!l->entry) {
        free(l);
        return NULL;
    }
    lane_entry_set_mask(l->entry, 1);
    lane_entry_set_focused(l->entry, 1);

    xcb_screen_t *scr = lane_server_screen(s);
    int sw = scr ? (int)scr->width_in_pixels : 800;
    int sh = scr ? (int)scr->height_in_pixels : 600;

    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_DIALOG;
    wo.override_redirect = 1;
    wo.x = 0;
    wo.y = 0;
    wo.w = sw;
    wo.h = sh;
    wo.title = "lane-lock";
    wo.app_name = "lane";
    wo.class_name = "lane-lock";
    wo.on_draw = lock_draw;
    wo.on_key = lock_on_key;
    wo.on_close = lock_on_close;
    wo.ud = l;
    l->win = lane_win_new(s, &wo);
    if (!l->win) {
        lane_entry_free(l->entry);
        free(l);
        return NULL;
    }
    lane_win_set_input_focus(l->win);
    lane_win_damage_all(l->win);
    lane_win_draw(l->win);
    return l;
}

int lane_lock_visible(const lane_lock *l)
{
    return l && l->win && !lane_win_is_destroyed(l->win);
}

int lane_lock_attempts(const lane_lock *l)
{
    return l ? l->attempts : 0;
}

lane_win *lane_lock_window(const lane_lock *l)
{
    return l ? l->win : NULL;
}

void lane_lock_free(lane_lock *l)
{
    if (!l) return;
    if (l->win && !l->closing) {
        l->closing = 1;
        lane_win_close(l->win, "lock liberado");
        l->win = NULL;
        l->closing = 0;
    }
    if (l->entry) lane_entry_free(l->entry);
    free(l);
}
