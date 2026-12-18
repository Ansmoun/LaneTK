#include "lane/prompt.h"
#include "lane/entry.h"
#include "lane/log.h"
#include "lane/screens.h"
#include "lane/text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define K_ESCAPE 0xff1bU
#define LANE_PROMPT_PAD 20.0
#define LANE_PROMPT_SPACING 12.0
#define LANE_PROMPT_TITLE_H 20.0
#define LANE_PROMPT_ENTRY_H 30.0
#define LANE_PROMPT_HINT_H 14.0

struct lane_prompt {
    lane_server *srv;
    lane_win *parent;
    lane_win *win;
    lane_entry *entry;

    char title[128];
    char hint[128];

    lane_color bg, fg, muted, accent, entry_bg, entry_border;

    lane_prompt_submit_fn on_submit;
    lane_prompt_cancel_fn on_cancel;
    void *ud;
};

static long long prompt_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

lane_prompt *lane_prompt_new(lane_server *s, lane_win *parent)
{
    lane_prompt *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->srv = s;
    p->parent = parent;
    p->bg = lane_color_rgba(0.11, 0.11, 0.14, 1.0);
    p->fg = lane_color_rgba(0.93, 0.93, 0.95, 1.0);
    p->muted = lane_color_rgba(0.55, 0.57, 0.62, 1.0);
    p->accent = lane_color_rgba(0.90, 0.72, 0.25, 1.0);
    p->entry_bg = lane_color_rgba(0.17, 0.17, 0.21, 1.0);
    p->entry_border = lane_color_rgba(0.34, 0.34, 0.40, 1.0);
    return p;
}

void lane_prompt_free(lane_prompt *p)
{
    if (!p) return;
    lane_prompt_close(p);
    free(p);
}

void lane_prompt_set_colors(lane_prompt *p, lane_color bg, lane_color fg,
                            lane_color muted, lane_color accent,
                            lane_color entry_bg, lane_color entry_border)
{
    if (!p) return;
    p->bg = bg;
    p->fg = fg;
    p->muted = muted;
    p->accent = accent;
    p->entry_bg = entry_bg;
    p->entry_border = entry_border;
}

const char *lane_prompt_text(const lane_prompt *p)
{
    return p && p->entry ? lane_entry_text(p->entry) : "";
}

static void prompt_detach_entry(lane_prompt *p)
{
    if (p->entry) {
        lane_entry *e = p->entry;
        p->entry = NULL;
        e->on_submit = NULL;
        e->on_cancel = NULL;
        e->event_ud = NULL;
        lane_entry_free(e);
    }
}

static void prompt_close_internal(lane_prompt *p, int notify_cancel)
{
    if (!p || !p->win) return;
    lane_win *w = p->win;
    prompt_detach_entry(p);
    p->win = NULL;
    if (!lane_win_is_destroyed(w)) lane_win_close(w, "prompt cerrado");
    if (notify_cancel && p->on_cancel) p->on_cancel(p, p->ud);
}

static void prompt_ev_submit(lane_entry *e, void *ud)
{
    lane_prompt *p = ud;
    (void)e;
    char *text = NULL;
    const char *cur = lane_entry_text(e);
    text = strdup(cur ? cur : "");
    if (!text) {
        prompt_close_internal(p, 0);
        return;
    }
    lane_win *w = p->win;
    prompt_detach_entry(p);
    p->win = NULL;
    if (w && !lane_win_is_destroyed(w)) lane_win_close(w, "prompt submit");
    if (p->on_submit) p->on_submit(p, text, p->ud);
    free(text);
}

static void prompt_ev_cancel(lane_entry *e, void *ud)
{
    (void)e;
    prompt_close_internal(ud, 1);
}

static void prompt_on_key(lane_win *win, const lane_key *k, void *ud)
{
    lane_prompt *p = ud;
    (void)win;
    if (!k->pressed || !p->entry) return;
    uint32_t unicode = 0;
    const unsigned char *u = (const unsigned char *)k->text;
    if (u[0] < 0x80) {
        unicode = u[0];
    } else if ((u[0] & 0xe0) == 0xc0 && (u[1] & 0xc0) == 0x80) {
        unicode = ((uint32_t)(u[0] & 0x1f) << 6) | (u[1] & 0x3f);
    } else if ((u[0] & 0xf0) == 0xe0 && (u[1] & 0xc0) == 0x80 &&
               (u[2] & 0xc0) == 0x80) {
        unicode = ((uint32_t)(u[0] & 0x0f) << 12) |
                  ((uint32_t)(u[1] & 0x3f) << 6) | (u[2] & 0x3f);
    }
    lane_entry_key(p->entry, k->keysym, unicode);
}

static void prompt_on_draw(lane_win *win, lane_draw *d, void *ud)
{
    lane_prompt *p = ud;
    (void)win;
    lane_draw_clear(d, p->bg);
    lane_draw_rect_outline(d, 1.0, 1.0, d->w - 2, d->h - 2, p->accent, 2.0);

    double cx = LANE_PROMPT_PAD;
    double cw = d->w - 2 * LANE_PROMPT_PAD;

    lane_text *title = lane_text_new("DejaVu Sans Bold 12", p->fg, p->title);
    if (title) {
        lane_text_set_align(title, LANE_ALIGN_CENTER);
        lane_text_set_valign(title, LANE_VALIGN_CENTER);
        lane_text_draw(title, d, cx, LANE_PROMPT_PAD, cw,
                       LANE_PROMPT_TITLE_H);
        lane_text_free(title);
    }

    if (p->entry) {
        long long ms = prompt_now_ms();
        lane_entry_draw(p->entry, d, cx,
                        LANE_PROMPT_PAD + LANE_PROMPT_TITLE_H +
                            LANE_PROMPT_SPACING,
                        cw, LANE_PROMPT_ENTRY_H, (int)(ms / 500) % 2);
    }

    lane_text *hint = lane_text_new("DejaVu Sans 9", p->muted, p->hint);
    if (hint) {
        lane_text_set_align(hint, LANE_ALIGN_CENTER);
        lane_text_set_valign(hint, LANE_VALIGN_CENTER);
        lane_text_draw(hint, d, cx,
                       LANE_PROMPT_PAD + LANE_PROMPT_TITLE_H +
                           LANE_PROMPT_SPACING + LANE_PROMPT_ENTRY_H +
                           LANE_PROMPT_SPACING,
                       cw, LANE_PROMPT_HINT_H);
        lane_text_free(hint);
    }
}

static void prompt_on_close(lane_win *win, void *ud)
{
    lane_prompt *p = ud;
    (void)win;
    if (p->win == win) {
        p->win = NULL;
        prompt_detach_entry(p);
    }
}

void lane_prompt_key(lane_prompt *p, uint32_t keysym, const char *text)
{
    if (!p || !p->entry) return;
    uint32_t unicode = 0;
    const unsigned char *u = (const unsigned char *)(text ? text : "");
    if (u[0] < 0x80) {
        unicode = u[0];
    } else if ((u[0] & 0xe0) == 0xc0 && (u[1] & 0xc0) == 0x80) {
        unicode = ((uint32_t)(u[0] & 0x1f) << 6) | (u[1] & 0x3f);
    } else if ((u[0] & 0xf0) == 0xe0 && (u[1] & 0xc0) == 0x80 &&
               (u[2] & 0xc0) == 0x80) {
        unicode = ((uint32_t)(u[0] & 0x0f) << 12) |
                  ((uint32_t)(u[1] & 0x3f) << 6) | (u[2] & 0x3f);
    }
    lane_entry_key(p->entry, keysym, unicode);
}

void lane_prompt_show(lane_prompt *p, const lane_prompt_opts *opts)
{
    if (!p || !p->srv || !opts) return;
    lane_prompt_close(p);

    snprintf(p->title, sizeof p->title, "%s",
             opts->title && *opts->title ? opts->title : "Entrada");
    snprintf(p->hint, sizeof p->hint, "%s",
             opts->hint && *opts->hint
                 ? opts->hint
                 : "Enter para confirmar \xc2\xb7 Esc para cancelar");
    p->on_submit = opts->on_submit;
    p->on_cancel = opts->on_cancel;
    p->ud = opts->ud;

    int w = opts->width > 0 ? opts->width : 400;
    int h = opts->height > 0 ? opts->height : 130;

    int px = 0, py = 0;
    int have_pos = 0;
    if (p->parent && !lane_win_is_destroyed(p->parent)) {
        int pax = 0, pay = 0, paw = 0, pah = 0;
        lane_win_geometry(p->parent, &pax, &pay, &paw, &pah);
        if (paw > 0 && pah > 0) {
            px = pax + (paw - w) / 2;
            py = pay + (pah - h) / 2;
            have_pos = 1;
        }
    }
    if (!have_pos) {
        int cx = 0, cy = 0;
        if (lane_server_query_pointer(p->srv, &cx, &cy) == 0) {
            lane_screen screens[16];
            int n = lane_screens_list(screens, 16);
            if (n > 0) {
                int idx = 0;
                for (int i = 0; i < n; i++) {
                    if (cx >= screens[i].x &&
                        cx < screens[i].x + screens[i].w &&
                        cy >= screens[i].y &&
                        cy < screens[i].y + screens[i].h) {
                        idx = i;
                        break;
                    }
                }
                px = screens[idx].x + (screens[idx].w - w) / 2;
                py = screens[idx].y + (screens[idx].h - h) / 2;
            } else {
                px = cx - w / 2;
                py = cy - h / 2;
            }
            have_pos = 1;
        }
    }
    if (px < 0) px = 0;
    if (py < 0) py = 0;

    lane_entry *e = lane_entry_new("DejaVu Sans 12");
    if (!e) return;
    p->entry = e;
    lane_entry_set_mask(e, opts->mask != 0);
    lane_entry_set_colors(e, p->fg, p->accent, p->entry_bg, p->entry_border);
    lane_entry_set_padding(e, 10, 6);
    lane_entry_set_events(e, prompt_ev_submit, prompt_ev_cancel, NULL, NULL,
                          NULL, p);
    lane_entry_set_focused(e, 1);

    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_MENU;
    wo.override_redirect = 1;
    wo.x = px;
    wo.y = py;
    wo.w = w;
    wo.h = h;
    wo.title = p->title;
    wo.disable_q_close = 1;
    wo.on_draw = prompt_on_draw;
    wo.on_key = prompt_on_key;
    wo.on_close = prompt_on_close;
    wo.ud = p;
    p->win = lane_win_new(p->srv, &wo);
    if (!p->win) {
        prompt_detach_entry(p);
        return;
    }
    lane_win_set_input_focus(p->win);
    lane_win_draw(p->win);
}

void lane_prompt_close(lane_prompt *p)
{
    prompt_close_internal(p, 0);
}

int lane_prompt_visible(const lane_prompt *p)
{
    return p && p->win && !lane_win_is_destroyed(p->win);
}
