#include "lane/entry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define K_Return 0xff0d
#define K_Escape 0xff1b
#define K_BackSpace 0xff08
#define K_Delete 0xffff
#define K_Left 0xff51
#define K_Right 0xff53
#define K_Home 0xff50
#define K_End 0xff57
#define K_Up 0xff52
#define K_Down 0xff54

static void entry_destroy(lane_widget *w) { (void)w; }

static uint32_t entry_unicode_from_text(const char *text)
{
    const unsigned char *s = (const unsigned char *)text;
    if (!s || !*s) return 0;
    if (s[0] < 0x80) return s[0];
    if ((s[0] & 0xe0) == 0xc0 && (s[1] & 0xc0) == 0x80)
        return ((uint32_t)(s[0] & 0x1f) << 6) | (uint32_t)(s[1] & 0x3f);
    if ((s[0] & 0xf0) == 0xe0 && (s[1] & 0xc0) == 0x80 &&
        (s[2] & 0xc0) == 0x80)
        return ((uint32_t)(s[0] & 0x0f) << 12) |
               ((uint32_t)(s[1] & 0x3f) << 6) | (uint32_t)(s[2] & 0x3f);
    if ((s[0] & 0xf8) == 0xf0 && (s[1] & 0xc0) == 0x80 &&
        (s[2] & 0xc0) == 0x80 && (s[3] & 0xc0) == 0x80)
        return ((uint32_t)(s[0] & 0x07) << 18) |
               ((uint32_t)(s[1] & 0x3f) << 12) |
               ((uint32_t)(s[2] & 0x3f) << 6) | (uint32_t)(s[3] & 0x3f);
    return 0;
}

static int entry_base_key(lane_widget *w, uint32_t keysym, const char *text,
                          unsigned mods, int pressed, void *ud)
{
    (void)w;
    (void)mods;
    if (!pressed) return 0;
    return lane_entry_key(ud, keysym, entry_unicode_from_text(text));
}

static void entry_base_focus(lane_widget *w, int value, void *ud)
{
    (void)w;
    lane_entry_set_focused(ud, value);
}

lane_entry *lane_entry_new(const char *font_desc)
{
    lane_entry *e = calloc(1, sizeof *e);
    if (!e) return NULL;
    e->base = lane_widget_new(NULL);
    if (!e->base) { free(e); return NULL; }
    snprintf(e->font_desc, sizeof e->font_desc, "%s",
             font_desc && *font_desc ? font_desc : "DejaVu Sans 12");
    e->padding_x = 8;
    e->padding_y = 4;
    e->corner_radius = 4;
    e->color_text = lane_color_rgba(0.95, 0.95, 0.95, 1.0);
    e->color_cursor = lane_color_rgba(0.95, 0.85, 0.30, 1.0);
    e->color_selection = lane_color_rgba(0.25, 0.42, 0.65, 1.0);
    e->color_placeholder = lane_color_rgba(0.34, 0.36, 0.40, 1.0);
    e->base->w = 100;
    e->base->h = 26;
    e->base->cud = e;
    e->base->event_ud = e;
    e->base->on_key = entry_base_key;
    e->base->on_focus = entry_base_focus;
    e->base->destroy = entry_destroy;
    return e;
}

void lane_entry_free(lane_entry *e)
{
    if (!e) return;
    free(e->text);
    free(e->placeholder);
    e->base->destroy = entry_destroy;
    lane_widget_free(e->base);
    free(e);
}

static void entry_changed(lane_entry *e)
{
    if (e->on_change) e->on_change(e, e->event_ud);
}

void lane_entry_set_text(lane_entry *e, const char *t)
{
    if (!e) return;
    free(e->text);
    e->cap = e->len = 0;
    e->text = NULL;
    if (t && *t) {
        e->cap = (int)strlen(t) + 1;
        e->text = malloc((size_t)e->cap);
        if (e->text) {
            memcpy(e->text, t, strlen(t) + 1);
            e->len = (int)strlen(t);
        } else {
            e->cap = e->len = 0;
        }
    }
    e->cursor_pos = e->len;
    e->sel_start = e->sel_end = -1;
    entry_changed(e);
}

const char *lane_entry_text(const lane_entry *e)
{
    return e && e->text ? e->text : "";
}

void lane_entry_set_placeholder(lane_entry *e, const char *p)
{
    if (!e) return;
    free(e->placeholder);
    e->placeholder = p && *p ? strdup(p) : NULL;
}

void lane_entry_set_mask(lane_entry *e, int mask) { if (e) e->mask = mask; }

void lane_entry_set_focused(lane_entry *e, int v)
{
    if (!e) return;
    v = v ? 1 : 0;
    if (e->focused == v) return;
    e->focused = v;
    if (e->base) e->base->focused = v;
    if (!v) { e->sel_start = e->sel_end = -1; }
}

int lane_entry_focused(const lane_entry *e) { return e ? e->focused : 0; }

void lane_entry_set_colors(lane_entry *e, lane_color text, lane_color cursor,
                           lane_color bg, lane_color border)
{
    if (!e) return;
    e->color_text = text;
    e->color_cursor = cursor;
    e->color_bg = bg;
    e->has_bg = 1;
    e->color_border = border;
    e->has_border = 1;
}

void lane_entry_set_padding(lane_entry *e, double px, double py)
{
    if (!e) return;
    if (px >= 0) e->padding_x = px;
    if (py >= 0) e->padding_y = py;
}

void lane_entry_set_events(lane_entry *e, lane_entry_event_fn submit,
                           lane_entry_event_fn cancel,
                           lane_entry_event_fn change,
                           lane_entry_event_fn up, lane_entry_event_fn down,
                           void *ud)
{
    if (!e) return;
    e->on_submit = submit;
    e->on_cancel = cancel;
    e->on_change = change;
    e->on_up = up;
    e->on_down = down;
    e->event_ud = ud;
}

static int utf8_len(uint8_t b)
{
    if (b < 0x80) return 1;
    if ((b & 0xe0) == 0xc0) return 2;
    if ((b & 0xf0) == 0xe0) return 3;
    if ((b & 0xf8) == 0xf0) return 4;
    return 1;
}

static int char_count_before(const char *s, int byte_pos)
{
    int i = 0, bp = 0;
    while (s[bp] && bp < byte_pos) { bp += utf8_len((uint8_t)s[bp]); i++; }
    return i;
}

static int byte_index_of_char_index(const char *s, int char_idx)
{
    int i = 0, bp = 0;
    while (s[bp] && i < char_idx) { bp += utf8_len((uint8_t)s[bp]); i++; }
    return bp;
}

static int sel_active(const lane_entry *e)
{
    return e->sel_start >= 0 && e->sel_end > e->sel_start;
}

static int entry_delete_selection(lane_entry *e)
{
    if (!sel_active(e)) return 0;
    memmove(e->text + e->sel_start, e->text + e->sel_end,
            (size_t)(e->len - e->sel_end) + 1);
    e->len -= e->sel_end - e->sel_start;
    e->cursor_pos = e->sel_start;
    e->sel_start = e->sel_end = -1;
    entry_changed(e);
    return 1;
}

void lane_entry_select_all(lane_entry *e)
{
    if (!e || e->len == 0) return;
    e->sel_start = 0;
    e->sel_end = e->len;
    e->cursor_pos = e->len;
}

void lane_entry_clear_selection(lane_entry *e)
{
    if (!e) return;
    e->sel_start = e->sel_end = -1;
}

static void entry_insert(lane_entry *e, const char *ch)
{
    if (!e || !ch || !*ch) return;
    entry_delete_selection(e);
    int cl = (int)strlen(ch);
    if (!e->text || e->len + cl + 1 > e->cap) {
        int ncap = e->cap > 0 ? e->cap : 32;
        while (e->len + cl + 1 > ncap) ncap *= 2;
        char *nt = realloc(e->text, (size_t)ncap);
        if (!nt) return;
        e->text = nt;
        e->cap = ncap;
    }
    memmove(e->text + e->cursor_pos + cl, e->text + e->cursor_pos,
            (size_t)(e->len - e->cursor_pos) + 1);
    memcpy(e->text + e->cursor_pos, ch, (size_t)cl);
    e->text[e->len + cl] = '\0';
    e->len += cl;
    e->cursor_pos += cl;
    entry_changed(e);
}

static int prev_char_start(const char *s, int pos)
{
    int p = pos - 1;
    while (p > 0 && ((uint8_t)s[p] & 0xc0) == 0x80) p--;
    return p;
}

static void entry_backspace(lane_entry *e)
{
    if (!e) return;
    if (entry_delete_selection(e)) return;
    if (e->cursor_pos <= 0 || !e->text) return;
    int start = prev_char_start(e->text, e->cursor_pos);
    int cl = e->cursor_pos - start;
    if (cl <= 0) return;
    memmove(e->text + start, e->text + e->cursor_pos,
            (size_t)(e->len - e->cursor_pos) + 1);
    e->len -= cl;
    e->cursor_pos = start;
    entry_changed(e);
}

static void entry_delete_fwd(lane_entry *e)
{
    if (!e) return;
    if (entry_delete_selection(e)) return;
    if (e->cursor_pos >= e->len || !e->text) return;
    int cl = utf8_len((uint8_t)e->text[e->cursor_pos]);
    memmove(e->text + e->cursor_pos, e->text + e->cursor_pos + cl,
            (size_t)(e->len - e->cursor_pos - cl) + 1);
    e->len -= cl;
    entry_changed(e);
}

static void entry_move_left(lane_entry *e)
{
    lane_entry_clear_selection(e);
    if (e->cursor_pos <= 0 || !e->text) return;
    e->cursor_pos = prev_char_start(e->text, e->cursor_pos);
}

static void entry_move_right(lane_entry *e)
{
    lane_entry_clear_selection(e);
    if (e->cursor_pos >= e->len) return;
    e->cursor_pos += utf8_len((uint8_t)e->text[e->cursor_pos]);
}

int lane_entry_key(lane_entry *e, uint32_t keysym, uint32_t unicode)
{
    if (!e || !e->focused) return 0;
    switch (keysym) {
    case K_Return:
        if (e->on_submit) e->on_submit(e, e->event_ud);
        return 1;
    case K_Escape:
        if (e->on_cancel) e->on_cancel(e, e->event_ud);
        return 1;
    case K_BackSpace: entry_backspace(e); return 1;
    case K_Delete: entry_delete_fwd(e); return 1;
    case K_Left: entry_move_left(e); return 1;
    case K_Right: entry_move_right(e); return 1;
    case K_Home: lane_entry_clear_selection(e); e->cursor_pos = 0; return 1;
    case K_End: lane_entry_clear_selection(e); e->cursor_pos = e->len; return 1;
    case K_Up:
        if (e->on_up) { e->on_up(e, e->event_ud); return 1; }
        return 0;
    case K_Down:
        if (e->on_down) { e->on_down(e, e->event_ud); return 1; }
        return 0;
    default: break;
    }
    if (unicode >= 32) {
        char ch[5];
        int n = 0;
        if (unicode < 0x80) { ch[n++] = (char)unicode; }
        else if (unicode < 0x800) {
            ch[n++] = (char)(0xc0 | (unicode >> 6));
            ch[n++] = (char)(0x80 | (unicode & 0x3f));
        } else if (unicode < 0x10000) {
            ch[n++] = (char)(0xe0 | (unicode >> 12));
            ch[n++] = (char)(0x80 | ((unicode >> 6) & 0x3f));
            ch[n++] = (char)(0x80 | (unicode & 0x3f));
        } else {
            ch[n++] = (char)(0xf0 | (unicode >> 18));
            ch[n++] = (char)(0x80 | ((unicode >> 12) & 0x3f));
            ch[n++] = (char)(0x80 | ((unicode >> 6) & 0x3f));
            ch[n++] = (char)(0x80 | (unicode & 0x3f));
        }
        ch[n] = '\0';
        entry_insert(e, ch);
        return 1;
    }
    return 0;
}

void lane_entry_draw(lane_entry *e, lane_draw *d, double x, double y,
                     double w, double h, int blink_phase)
{
    if (!e || !d) return;
    if (e->has_bg) lane_draw_rect(d, x, y, w, h, e->color_bg);
    if (e->has_border)
        lane_draw_rect_outline(d, x + 0.5, y + 0.5, w - 1, h - 1,
                               e->color_border, 1.0);

    const char *disp = e->text ? e->text : "";
    char *masked = NULL;
    if (e->mask) {
        int n = char_count_before(disp, e->len);
        masked = malloc((size_t)n * 4 + 1);
        if (masked) {
            for (int i = 0; i < n; i++) memcpy(masked + i * 3 + 1, "", 0);
            strcpy(masked, "");
            for (int i = 0; i < n; i++) strcat(masked, "\u25cf");
            disp = masked;
        }
    }

    if (sel_active(e)) {
        int cs = char_count_before(disp, e->sel_start);
        int ce = char_count_before(disp, e->sel_end);
        double xs = x + e->padding_x, xe = xs;
        if (!e->mask) {
            char *b1 = strndup(disp, (size_t)byte_index_of_char_index(disp, cs));
            char *b2 = strndup(disp, (size_t)byte_index_of_char_index(disp, ce));
            if (b1 && b2) {
                double w1 = 0, w2 = 0;
                lane_draw_text_width(d, e->font_desc, b1, &w1);
                lane_draw_text_width(d, e->font_desc, b2, &w2);
                xs = x + e->padding_x + w1;
                xe = x + e->padding_x + w2;
            }
            free(b1);
            free(b2);
        } else {
            double cw = 0;
            lane_draw_text_width(d, e->font_desc, "\xe2\x97\x8f", &cw);
            xs = x + e->padding_x + cs * cw;
            xe = x + e->padding_x + ce * cw;
        }
        lane_draw_rect(d, xs, y + 2, xe - xs, h - 4, e->color_selection);
    }

    if (e->len == 0 && e->placeholder) {
        lane_draw_text(d, x + e->padding_x, y + e->padding_y,
                       e->font_desc,
                       e->has_placeholder_color ? e->color_placeholder
                                                : e->color_placeholder,
                       e->placeholder);
    } else {
        lane_draw_text(d, x + e->padding_x, y + e->padding_y,
                       e->font_desc, e->color_text, disp);
    }

    if (e->focused && blink_phase) {
        double cw = 0;
        if (!e->mask) {
            int ci = char_count_before(disp, e->cursor_pos);
            char *before = strndup(disp, (size_t)byte_index_of_char_index(disp, ci));
            if (before) {
                lane_draw_text_width(d, e->font_desc, before, &cw);
                free(before);
            }
        } else {
            lane_draw_text_width(d, e->font_desc, "\xe2\x97\x8f", &cw);
            cw *= char_count_before(disp, e->cursor_pos);
        }
        double cx = x + e->padding_x + cw;
        lane_draw_rect(d, cx, y + 2, 1.5, h - 4, e->color_cursor);
    }
    free(masked);
}
