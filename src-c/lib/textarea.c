#include "lane/textarea.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LANE_TA_CHUNK 256

void lane_textarea_init(lane_textarea *t, const char *font_desc,
                        lane_color fg, lane_color bg)
{
    memset(t, 0, sizeof *t);
    t->cap = LANE_TA_CHUNK;
    t->buf = malloc(t->cap);
    if (!t->buf) abort();
    t->buf[0] = '\0';
    snprintf(t->font_desc, sizeof t->font_desc, "%s",
             font_desc ? font_desc : "DejaVu Sans Mono 11");
    t->fg = fg;
    t->bg = bg;
    t->cursor = lane_color_rgba(1.0, 1.0, 1.0, 0.8);
}

void lane_textarea_free(lane_textarea *t)
{
    free(t->buf);
    t->buf = NULL;
    t->len = t->cap = t->cur = 0;
}

static int lane_ta_reserve(lane_textarea *t, size_t need)
{
    if (need + 1 <= t->cap) return 0;
    size_t ncap = t->cap;
    while (ncap < need + 1) ncap *= 2;
    char *nb = realloc(t->buf, ncap);
    if (!nb) return -1;
    t->buf = nb;
    t->cap = ncap;
    return 0;
}

int lane_textarea_load(lane_textarea *t, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    t->len = 0;
    t->cur = 0;
    t->modified = 0;
    char chunk[4096];
    size_t n;
    while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) {
        if (lane_ta_reserve(t, t->len + n) != 0) { fclose(f); return -1; }
        memcpy(t->buf + t->len, chunk, n);
        t->len += n;
    }
    if (lane_ta_reserve(t, t->len) != 0) { fclose(f); return -1; }
    t->buf[t->len] = '\0';
    fclose(f);
    return 0;
}

int lane_textarea_save(const lane_textarea *t, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    if (t->len && fwrite(t->buf, 1, t->len, f) != t->len) {
        fclose(f);
        return -1;
    }
    fclose(f);
    return 0;
}

static int lane_ta_is_utf8_lead(char c)
{
    return ((unsigned char)c & 0xC0) != 0x80;
}

void lane_textarea_insert(lane_textarea *t, const char *text)
{
    if (!text || !*text) return;
    size_t n = strlen(text);
    if (lane_ta_reserve(t, t->len + n) != 0) return;
    memmove(t->buf + t->cur + n, t->buf + t->cur, t->len - t->cur);
    memcpy(t->buf + t->cur, text, n);
    t->cur += n;
    t->len += n;
    t->buf[t->len] = '\0';
    t->modified = 1;
}

static void lane_ta_backspace(lane_textarea *t)
{
    if (t->cur == 0) return;
    size_t s = t->cur;
    while (s > 0 && !lane_ta_is_utf8_lead(t->buf[s - 1])) s--;
    if (s == 0) return;
    memmove(t->buf + s - 1, t->buf + t->cur, t->len - t->cur);
    t->len -= t->cur - (s - 1);
    t->cur = s - 1;
    t->buf[t->len] = '\0';
    t->modified = 1;
}

static void lane_ta_delete(lane_textarea *t)
{
    if (t->cur >= t->len) return;
    size_t e = t->cur + 1;
    while (e < t->len && !lane_ta_is_utf8_lead(t->buf[e])) e++;
    memmove(t->buf + t->cur, t->buf + e, t->len - e);
    t->len -= e - t->cur;
    t->buf[t->len] = '\0';
    t->modified = 1;
}

static size_t lane_ta_line_start(const lane_textarea *t, size_t pos)
{
    size_t s = pos;
    while (s > 0 && t->buf[s - 1] != '\n') s--;
    return s;
}

static size_t lane_ta_line_end(const lane_textarea *t, size_t pos)
{
    size_t e = pos;
    while (e < t->len && t->buf[e] != '\n') e++;
    return e;
}

static void lane_ta_move_line(lane_textarea *t, int dir)
{
    size_t ls = lane_ta_line_start(t, t->cur);
    size_t col = t->cur - ls;
    if (dir < 0) {
        if (ls == 0) return;
        size_t pls = lane_ta_line_start(t, ls - 1);
        size_t pe = lane_ta_line_end(t, ls - 1);
        size_t plen = pe - pls;
        t->cur = pls + (col < plen ? col : plen);
    } else {
        size_t le = lane_ta_line_end(t, t->cur);
        if (le >= t->len) return;
        size_t nls = le + 1;
        size_t nle = lane_ta_line_end(t, nls);
        size_t nlen = nle - nls;
        t->cur = nls + (col < nlen ? col : nlen);
    }
    t->modified = 1;
}

void lane_textarea_key(lane_textarea *t, unsigned keysym)
{
    enum {
        XK_BackSpace = 0xff08, XK_Tab = 0xff09, XK_Return = 0xff0d,
        XK_Escape = 0xff1b, XK_Home = 0xff50, XK_Left = 0xff51,
        XK_Up = 0xff52, XK_Right = 0xff53, XK_Down = 0xff53 + 1,
        XK_End = 0xff57, XK_Delete = 0xffff,
    };
    (void)XK_Tab; (void)XK_Escape;
    switch (keysym) {
    case XK_BackSpace: lane_ta_backspace(t); break;
    case XK_Delete:    lane_ta_delete(t); break;
    case XK_Return:    lane_textarea_insert(t, "\n"); break;
    case XK_Left:
        if (t->cur > 0) {
            t->cur--;
            while (t->cur > 0 && !lane_ta_is_utf8_lead(t->buf[t->cur])) t->cur--;
        }
        break;
    case XK_Right:
        if (t->cur < t->len) {
            t->cur++;
            while (t->cur < t->len && !lane_ta_is_utf8_lead(t->buf[t->cur])) t->cur++;
        }
        break;
    case XK_Up:   lane_ta_move_line(t, -1); break;
    case XK_Down: lane_ta_move_line(t, 1); break;
    case XK_Home: t->cur = lane_ta_line_start(t, t->cur); break;
    case XK_End:  t->cur = lane_ta_line_end(t, t->cur); break;
    default: break;
    }
}

size_t lane_textarea_line_count(const lane_textarea *t)
{
    size_t n = 1;
    for (size_t i = 0; i < t->len; i++)
        if (t->buf[i] == '\n') n++;
    return n;
}

size_t lane_textarea_cursor_line(const lane_textarea *t)
{
    size_t n = 1;
    for (size_t i = 0; i < t->cur; i++)
        if (t->buf[i] == '\n') n++;
    return n;
}

size_t lane_textarea_cursor_col(const lane_textarea *t)
{
    return t->cur - lane_ta_line_start(t, t->cur);
}

void lane_textarea_draw(lane_textarea *t, lane_draw *d,
                        double x, double y, double w, double h)
{
    lane_draw_rect(d, x, y, w, h, t->bg);

    const double line_h = 18.0;
    const double pad = 6.0;
    size_t first = (size_t)((-t->scroll_y) / line_h);
    if (first > 0 && (double)first * line_h > -t->scroll_y) first--;
    double cy = y + pad + (double)first * line_h + t->scroll_y;

    size_t pos = 0;
    for (size_t line = 0; pos <= t->len; line++) {
        size_t le = lane_ta_line_end(t, pos);
        double ly = cy + (double)line * line_h;
        if (ly > y + h) break;

        if (t->cur >= pos && t->cur <= le) {
            double cw = 0;
            char saved = t->buf[t->cur];
            t->buf[t->cur] = '\0';
            lane_draw_text_width(d, t->font_desc, t->buf + pos, &cw);
            t->buf[t->cur] = saved;
            lane_draw_rect(d, x + pad + cw, ly - 1.0, 1.5, line_h - 2.0,
                           t->cursor);
        }
        if (le > pos) {
            char saved = t->buf[le];
            t->buf[le] = '\0';
            lane_draw_text(d, x + pad, ly, t->font_desc, t->fg, t->buf + pos);
            t->buf[le] = saved;
        }
        if (le >= t->len) break;
        pos = le + 1;
    }
}
