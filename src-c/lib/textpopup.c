#include "lane/textpopup.h"
#include "lane/button.h"
#include "lane/kv.h"
#include "lane/log.h"
#include "lane/scroll.h"
#include "lane/screens.h"
#include "lane/text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LANE_TP_PAD 14.0
#define LANE_TP_SPACING 8.0
#define LANE_TP_HEADER_H 26.0
#define LANE_TP_META_ROW_H 18.0
#define LANE_TP_SB_W 14.0
#define LANE_TP_BODY_FONT "DejaVu Sans Mono 10"
#define LANE_TP_ROW_H 18.0

typedef struct {
    char *line;
    int urgent;      /* FATAL EXCEPTION / beginning of crash */
    int urgent_soft; /* lineas "at " en rojo tenue */
} tp_line;

static void tp_click(lane_textpopup *tp, double x, double y);

struct lane_textpopup {
    lane_server *srv;
    lane_win *win;

    char *title;
    lane_color bg, fg, muted, accent, separator, urgent;

    lane_button **buttons;  /* actions + cerrar; todos cierran o accionan */
    int nbuttons;
    lane_kv *kv;
    lane_scrollview *body;
    lane_scrollbar *body_sb;
    tp_line *lines;
    int nlines;
    lane_widget *content;
    lane_scrollview *content_sv;
    lane_scrollbar *content_sb;

    /* rects de layout (actualizados en cada draw) */
    double hdr_y, body_y, body_h;

    lane_textpopup_close_fn on_close;
    void *ud;
};

static void tp_free_lines(lane_textpopup *tp)
{
    for (int i = 0; i < tp->nlines; i++) free(tp->lines[i].line);
    free(tp->lines);
    tp->lines = NULL;
    tp->nlines = 0;
}

char **lane_textpopup_wrap_line(lane_draw *d, const char *text, double max_w,
                                const char *font, int *nout)
{
    if (nout) *nout = 0;
    if (!d || !text || !*text || max_w <= 0 || !font) return NULL;
    char **out = NULL;
    int n = 0, cap = 0;
    const char *rest = text;
    while (*rest) {
        double tw = 0, th = 0;
        lane_draw_text_extent(d, font, rest, &tw, &th);
        if (tw <= max_w) {
            if (n == cap) {
                cap = cap ? cap * 2 : 8;
                char **no = realloc(out, (size_t)cap * sizeof *no);
                if (!no) goto fail;
                out = no;
            }
            out[n] = strdup(rest);
            if (!out[n]) goto fail;
            n++;
            break;
        }
        /* busqueda binaria del punto de corte */
        size_t len = strlen(rest);
        size_t lo = 1, hi = len, cut = 1;
        while (lo <= hi) {
            size_t mid = (lo + hi) / 2;
            char *prefix = strndup(rest, mid);
            if (!prefix) goto fail;
            lane_draw_text_extent(d, font, prefix, &tw, &th);
            free(prefix);
            if (tw <= max_w) {
                cut = mid;
                lo = mid + 1;
            } else {
                if (mid == 0) break;
                hi = mid - 1;
            }
        }
        if (cut < 1) cut = 1;
        /* retroceder al ultimo espacio */
        size_t space = 0;
        for (size_t i = cut; i > 1; i--) {
            if (rest[i - 1] == ' ' || rest[i - 1] == '\t') {
                space = i - 1;
                break;
            }
        }
        size_t take = space > 1 ? space : cut;
        if (n == cap) {
            cap = cap ? cap * 2 : 8;
            char **no = realloc(out, (size_t)cap * sizeof *no);
            if (!no) goto fail;
            out = no;
        }
        out[n] = strndup(rest, take);
        if (!out[n]) goto fail;
        n++;
        rest += take;
        while (*rest == ' ' || *rest == '\t') rest++;
    }
    if (nout) *nout = n;
    return out;
fail:
    for (int i = 0; i < n; i++) free(out[i]);
    free(out);
    return NULL;
}

static void tp_build_lines(lane_textpopup *tp, lane_draw *d, const char *body,
                           double inner_w)
{
    tp_free_lines(tp);
    if (!body || !*body) {
        tp->lines = calloc(1, sizeof(tp_line));
        if (tp->lines) {
            tp->lines[0].line = strdup("");
            tp->nlines = tp->lines[0].line ? 1 : 0;
        }
        return;
    }
    int cap = 16;
    tp->lines = calloc((size_t)cap, sizeof(tp_line));
    if (!tp->lines) return;
    const char *p = body;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        char *raw = strndup(p, len);
        if (!raw) break;
        int nwr = 0;
        char **wr = lane_textpopup_wrap_line(d, raw, inner_w,
                                             LANE_TP_BODY_FONT, &nwr);
        if (!wr) {
            if (tp->nlines == cap) {
                int ncap = cap * 2;
                tp_line *nl2 = realloc(tp->lines,
                                       (size_t)ncap * sizeof(tp_line));
                if (!nl2) {
                    free(raw);
                    break;
                }
                tp->lines = nl2;
                cap = ncap;
            }
            tp->lines[tp->nlines].line = raw;
            tp->lines[tp->nlines].urgent =
                strstr(raw, "FATAL EXCEPTION") != NULL ||
                strstr(raw, "beginning of crash") != NULL;
            tp->lines[tp->nlines].urgent_soft = 0;
            tp->nlines++;
        } else {
            free(raw);
            for (int i = 0; i < nwr; i++) {
                if (tp->nlines == cap) {
                    int ncap = cap * 2;
                    tp_line *nl2 = realloc(tp->lines,
                                           (size_t)ncap * sizeof(tp_line));
                    if (!nl2) break;
                    tp->lines = nl2;
                    cap = ncap;
                }
                tp->lines[tp->nlines].line = wr[i];
                tp->lines[tp->nlines].urgent =
                    strstr(wr[i], "FATAL EXCEPTION") != NULL ||
                    strstr(wr[i], "beginning of crash") != NULL;
                tp->lines[tp->nlines].urgent_soft =
                    strncmp(wr[i], "at ", 3) == 0 ||
                    (wr[i][0] == '\t' && strncmp(wr[i] + 1, "at ", 3) == 0);
                tp->nlines++;
            }
            free(wr);
        }
        if (!nl) break;
        p = nl + 1;
    }
}

static void tp_body_draw_row(lane_draw *d, void *item, int idx, double y,
                             double row_h, double width, int hover,
                             lane_scrollview *v, double scroll_x)
{
    (void)idx;
    (void)row_h;
    (void)hover;
    (void)scroll_x;
    (void)width;
    tp_line *ln = item;
    lane_textpopup *self = v ? v->click_ud : NULL;
    lane_color fg = self ? self->fg : lane_color_rgba(0.9, 0.9, 0.9, 1.0);
    lane_color urgent = self ? self->urgent : fg;
    lane_color use = fg;
    if (ln->urgent) {
        use = urgent;
    } else if (ln->urgent_soft) {
        use = lane_color_rgba(urgent.r * 0.85, urgent.g * 0.85,
                              urgent.b * 0.85, 1.0);
    }
    lane_draw_text(d, 8, y + 2, LANE_TP_BODY_FONT, use,
                   ln->line ? ln->line : "");
}

static void tp_btn_click(lane_widget *w, double x, double y, void *ud)
{
    (void)w;
    (void)x;
    (void)y;
    lane_textpopup *tp = ud;
    lane_textpopup_close(tp);
}

typedef struct {
    lane_textpopup *tp;
    lane_textpopup_action_fn fn;
    void *ud;
} tp_action_holder;

static void tp_action_click(lane_widget *w, double x, double y, void *ud)
{
    (void)w;
    (void)x;
    (void)y;
    tp_action_holder *h = ud;
    lane_textpopup_close(h->tp);
    if (h->fn) h->fn(h->tp, h->ud);
}

static void tp_layout(lane_textpopup *tp, double H)
{
    double pad = LANE_TP_PAD;
    tp->hdr_y = pad;
    double y = pad + LANE_TP_HEADER_H + LANE_TP_SPACING;

    if (tp->kv) {
        int rows = lane_kv_count(tp->kv);
        y += rows * (LANE_TP_META_ROW_H + 2.0) + LANE_TP_SPACING;
    }

    if (!tp->body && !tp->content_sv) return;
    tp->body_y = y;
    tp->body_h = H - y - pad;
    if (tp->body_h < 40) tp->body_h = 40;
}

static void tp_on_draw(lane_win *win, lane_draw *d, void *ud)
{
    lane_textpopup *tp = ud;
    (void)win;
    lane_draw_clear(d, tp->bg);

    double W = d->w, H = d->h;
    tp_layout(tp, H);
    double pad = LANE_TP_PAD;
    double cy = tp->hdr_y + LANE_TP_HEADER_H / 2.0 - 9.0;

    lane_text *title = lane_text_new("DejaVu Sans Bold 13", tp->accent,
                                     tp->title);
    if (title) {
        lane_text_set_align(title, LANE_ALIGN_LEFT);
        lane_text_set_valign(title, LANE_VALIGN_CENTER);
        lane_text_draw(title, d, pad, tp->hdr_y,
                       W - 2 * pad, LANE_TP_HEADER_H);
        lane_text_free(title);
    }

    /* botones (actions + ×) anclados a la derecha del header */
    double bx = W - pad;
    for (int i = tp->nbuttons - 1; i >= 0; i--) {
        lane_button *b = tp->buttons[i];
        if (b->base->w <= 0) lane_button_measure(b, d);
        bx -= b->base->w;
        b->base->x = bx;
        b->base->y = cy;
        lane_button_draw(b, d);
        bx -= 6.0;
    }

    if (tp->kv)
        lane_kv_draw(tp->kv, d, pad, tp->hdr_y + LANE_TP_HEADER_H +
                                         LANE_TP_SPACING,
                     W - 2 * pad, 0);

    if (tp->body && tp->body_sb) {
        lane_scrollview_set_view_size(tp->body, W - 2 * pad - LANE_TP_SB_W,
                                      tp->body_h);
        lane_scrollview_set_content_height(
            tp->body, tp->nlines * LANE_TP_ROW_H);
        lane_scrollview_draw(tp->body, d, pad, tp->body_y,
                             W - 2 * pad - LANE_TP_SB_W, tp->body_h);
        lane_scrollbar_draw(tp->body_sb, d, pad, tp->body_y, W - 2 * pad,
                            tp->body_h);
    } else if (tp->content_sv && tp->content_sb) {
        lane_scrollview_set_view_size(tp->content_sv,
                                      W - 2 * pad - LANE_TP_SB_W,
                                      tp->body_h);
        lane_scrollview_draw(tp->content_sv, d, pad, tp->body_y,
                             W - 2 * pad - LANE_TP_SB_W, tp->body_h);
        lane_scrollbar_draw(tp->content_sb, d, pad, tp->body_y, W - 2 * pad,
                            tp->body_h);
    }
}

static void tp_on_key(lane_win *win, const lane_key *k, void *ud)
{
    (void)win;
    (void)k;
    (void)ud;
    /* Consumir TODO: sin esto el Esc cae en la cadena global de la
     * app y la cierra entera. */
}

static int tp_interceptor(lane_win *win, double x, double y, int button,
                          void *ud)
{
    (void)win;
    (void)x;
    (void)y;
    (void)button;
    lane_textpopup *tp = ud;
    lane_textpopup_close(tp);
    return 1;
}

static void tp_on_close(lane_win *win, void *ud)
{
    lane_textpopup *tp = ud;
    (void)win;
    if (tp->win == win) tp->win = NULL;
    /* limpiar interceptores instalados en las demas ventanas */
    int nw = lane_server_window_count(tp->srv);
    for (int i = 0; i < nw; i++) {
        lane_win *w = lane_server_window_at(tp->srv, i);
        if (w)
            lane_win_set_click_interceptor(w, NULL, NULL);
    }
}

static void tp_free(lane_textpopup *tp)
{
    if (!tp) return;
    for (int i = 0; i < tp->nbuttons; i++) {
        lane_button *b = tp->buttons[i];
        if (b->on_click == tp_action_click) free(b->ud);
        lane_button_free(b);
    }
    free(tp->buttons);
    if (tp->content_sb) lane_scrollbar_free(tp->content_sb);
    if (tp->content_sv) lane_scrollview_free(tp->content_sv);
    if (tp->body_sb) lane_scrollbar_free(tp->body_sb);
    if (tp->body) lane_scrollview_free(tp->body);
    if (tp->kv) lane_kv_free(tp->kv);
    tp_free_lines(tp);
    free(tp->title);
    free(tp);
}

static void tp_on_mouse(lane_win *win, double x, double y, int button,
                        int state, void *ud)
{
    lane_textpopup *tp = ud;
    (void)win;
    (void)state;
    if (button == 4 || button == 5) {
        if (tp->body)
            lane_scrollview_wheel(tp->body, button);
        else if (tp->content_sv)
            lane_scrollview_wheel(tp->content_sv, button);
        return;
    }
    if (button == 1)
        tp_click(tp, x, y);
}

static void tp_on_mouse_move(lane_win *win, double x, double y, void *ud)
{
    lane_textpopup *tp = ud;
    (void)win;
    if (tp->body_sb) lane_scrollbar_motion(tp->body_sb, x, y - tp->body_y);
    if (tp->content_sb)
        lane_scrollbar_motion(tp->content_sb, x, y - tp->body_y);
}

static void tp_on_mouse_release(lane_win *win, double x, double y, int button,
                                int state, void *ud)
{
    lane_textpopup *tp = ud;
    (void)win;
    (void)x;
    (void)y;
    (void)button;
    (void)state;
    if (tp->body_sb) lane_scrollbar_release(tp->body_sb);
    if (tp->content_sb) lane_scrollbar_release(tp->content_sb);
}

static void tp_click(lane_textpopup *tp, double x, double y)
{
    if (!tp) return;
    /* botones del header */
    for (int i = 0; i < tp->nbuttons; i++) {
        lane_widget *b = tp->buttons[i]->base;
        if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) {
            lane_widget_click(b, x - b->x, y - b->y);
            return;
        }
    }
    /* scrollbar del cuerpo (drag) */
    if (tp->body_sb && x < LANE_TP_PAD + LANE_TP_SB_W &&
        y >= tp->body_y && y < tp->body_y + tp->body_h)
        lane_scrollbar_press(tp->body_sb, LANE_TP_SB_W / 2.0,
                             y - tp->body_y, 1);
    else if (tp->content_sb && x < LANE_TP_PAD + LANE_TP_SB_W &&
             y >= tp->body_y && y < tp->body_y + tp->body_h)
        lane_scrollbar_press(tp->content_sb, LANE_TP_SB_W / 2.0,
                             y - tp->body_y, 1);
}

void lane_textpopup_close(lane_textpopup *tp)
{
    if (!tp) return;
    if (tp->win && !lane_win_is_destroyed(tp->win)) {
        lane_win *w = tp->win;
        tp->win = NULL;
        lane_win_close(w, "textpopup cerrado");
    } else {
        tp_on_close(NULL, tp);
    }
    if (tp->on_close) {
        lane_textpopup_close_fn cb = tp->on_close;
        void *cbud = tp->ud;
        tp->on_close = NULL;
        cb(tp, cbud);
    }
    tp_free(tp);
}

int lane_textpopup_visible(const lane_textpopup *tp)
{
    return tp && tp->win && !lane_win_is_destroyed(tp->win);
}

lane_win *lane_textpopup_window(const lane_textpopup *tp)
{
    return tp ? tp->win : NULL;
}

lane_textpopup *lane_textpopup_show(lane_server *s,
                                    const lane_textpopup_opts *opts)
{
    if (!s || !opts) return NULL;

    lane_textpopup *tp = calloc(1, sizeof *tp);
    if (!tp) return NULL;
    tp->srv = s;
    tp->title = strdup(opts->title && *opts->title ? opts->title : "Detalle");
    if (!tp->title) {
        free(tp);
        return NULL;
    }
    tp->bg = opts->bg;
    tp->fg = opts->fg;
    tp->muted = opts->muted;
    tp->accent = opts->accent;
    tp->separator = opts->separator;
    tp->urgent = opts->urgent;
    tp->on_close = opts->on_close;
    tp->ud = opts->ud;

    int W = opts->width > 0 ? opts->width : 720;
    int H = opts->height > 0 ? opts->height : 480;
    int px = opts->x, py = opts->y;
    if (!opts->has_pos) {
        int cx = 0, cy = 0;
        lane_screen screens[16];
        int n = 0;
        if (lane_server_query_pointer(s, &cx, &cy) == 0)
            n = lane_screens_list(screens, 16);
        if (n > 0) {
            int idx = 0;
            for (int i = 0; i < n; i++) {
                if (cx >= screens[i].x && cx < screens[i].x + screens[i].w &&
                    cy >= screens[i].y && cy < screens[i].y + screens[i].h) {
                    idx = i;
                    break;
                }
            }
            px = screens[idx].x + (screens[idx].w - W) / 2;
            py = screens[idx].y + (screens[idx].h - H) / 2;
        } else {
            px = cx - W / 2;
            py = cy - H / 2;
        }
    }
    if (px < 0) px = 0;
    if (py < 0) py = 0;

    /* KV de metadata */
    if (opts->meta_keys && opts->meta_vals && opts->nmeta > 0) {
        tp->kv = lane_kv_new(100.0, LANE_TP_META_ROW_H);
        if (tp->kv) {
            tp->kv->key_color = opts->muted;
            tp->kv->value_color = opts->fg;
            tp->kv->row_spacing = 2.0;
            char idbuf[16];
            for (int i = 0; i < opts->nmeta; i++) {
                snprintf(idbuf, sizeof idbuf, "k%d", i);
                lane_kv_add_row(tp->kv, idbuf, opts->meta_keys[i], "%s");
                lane_kv_set_text(tp->kv, idbuf,
                                 opts->meta_vals[i] ? opts->meta_vals[i]
                                                    : "\xe2\x80\x94");
            }
        }
    }

    /* cuerpo de texto */
    if (opts->body) {
        tp->body = lane_scrollview_new(LANE_TP_ROW_H, tp_body_draw_row);
        if (tp->body) {
            /* wrap con un draw temporal para medir */
            lane_draw m;
            double inner_w = (double)W - 2 * LANE_TP_PAD - LANE_TP_SB_W -
                             20.0;
            if (inner_w < 80) inner_w = 80;
            if (lane_draw_init_image(&m, 8, 8) == 0) {
                tp_build_lines(tp, &m, opts->body, inner_w);
                lane_draw_finish(&m);
            } else {
                tp_build_lines(tp, NULL, opts->body, inner_w);
            }
            void **items = NULL;
            if (tp->nlines > 0) {
                items = malloc((size_t)tp->nlines * sizeof *items);
                if (items) {
                    for (int i = 0; i < tp->nlines; i++)
                        items[i] = &tp->lines[i];
                    lane_scrollview_set_items(tp->body, items, tp->nlines);
                }
                free(items);
            }
            tp->body->click_ud = tp;
            tp->body_sb = lane_scrollbar_new(1, 4.0);
            if (tp->body_sb) {
                lane_scrollbar_set_colors(tp->body_sb, opts->separator,
                                          opts->accent);
                lane_scrollbar_set_step(tp->body_sb, 54.0);
                lane_scrollbar_set_auto_hide(tp->body_sb, 0);
                lane_scrolllink_bind(tp->body, tp->body_sb);
            }
        }
    } else if (opts->content) {
        tp->content = opts->content;
        double ch = opts->content_h > 0 ? opts->content_h : 200.0;
        tp->content_sv = lane_scrollview_new_content(opts->content, ch);
        if (tp->content_sv) {
            tp->content_sb = lane_scrollbar_new(1, 4.0);
            if (tp->content_sb) {
                lane_scrollbar_set_colors(tp->content_sb, opts->separator,
                                          opts->accent);
                lane_scrollbar_set_step(tp->content_sb, 60.0);
                lane_scrollbar_set_auto_hide(tp->content_sb, 0);
                lane_scrolllink_bind(tp->content_sv, tp->content_sb);
            }
        }
    }

    /* botones: actions + cerrar "×" */
    int nb = opts->nactions > 0 ? opts->nactions : 0;
    tp->buttons = calloc((size_t)nb + 1, sizeof(lane_button *));
    if (!tp->buttons) {
        lane_textpopup_close(tp);
        return NULL;
    }
    for (int i = 0; i < nb; i++) {
        tp_action_holder *h = malloc(sizeof *h);
        if (!h) continue;
        h->tp = tp;
        h->fn = opts->actions[i].fn;
        h->ud = opts->actions[i].ud;
        lane_button *b = lane_button_new(opts->actions[i].label,
                                         "DejaVu Sans 10", tp_action_click,
                                         h);
        if (!b) {
            free(h);
            continue;
        }
        lane_button_set_flat(b, 1);
        lane_button_set_padding(b, 10, 4);
        lane_button_set_corner_radius(b, 5);
        lane_button_set_colors(b, lane_color_rgba(0, 0, 0, 0), opts->muted,
                               opts->muted, lane_color_rgba(0, 0, 0, 0),
                               opts->fg);
        b->ud = h;
        tp->buttons[tp->nbuttons++] = b;
    }
    {
        lane_button *bx = lane_button_new("\xc3\x97", "DejaVu Sans Bold 14",
                                          tp_btn_click, tp);
        if (bx) {
            lane_button_set_flat(bx, 1);
            lane_button_set_padding(bx, 10, 2);
            lane_button_set_corner_radius(bx, 5);
            lane_button_set_colors(bx, lane_color_rgba(0, 0, 0, 0),
                                   opts->urgent, opts->urgent,
                                   lane_color_rgba(0, 0, 0, 0), opts->fg);
            tp->buttons[tp->nbuttons++] = bx;
        }
    }

    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_MENU;
    wo.override_redirect = 1;
    wo.x = px;
    wo.y = py;
    wo.w = W;
    wo.h = H;
    wo.title = tp->title;
    wo.disable_q_close = 1;
    wo.on_draw = tp_on_draw;
    wo.on_key = tp_on_key;
    wo.on_mouse = tp_on_mouse;
    wo.on_mouse_move = tp_on_mouse_move;
    wo.on_mouse_release = tp_on_mouse_release;
    wo.on_close = tp_on_close;
    wo.ud = tp;
    tp->win = lane_win_new(s, &wo);
    if (!tp->win) {
        tp->win = NULL;
        tp_on_close(NULL, tp);
        if (tp->on_close) {
            lane_textpopup_close_fn cb = tp->on_close;
            void *cbud = tp->ud;
            tp->on_close = NULL;
            cb(tp, cbud);
        }
        tp_free(tp);
        return NULL;
    }

    /* Interceptor en TODAS las ventanas del server excepto el popup:
     * los clicks sobre cualquiera de ellas cierran el popup. */
    int nw = lane_server_window_count(s);
    for (int i = 0; i < nw; i++) {
        lane_win *w = lane_server_window_at(s, i);
        if (w && w != tp->win)
            lane_win_set_click_interceptor(w, tp_interceptor, tp);
    }

    lane_win_damage_all(tp->win);
    lane_win_draw(tp->win);
    return tp;
}
