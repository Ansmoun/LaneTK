#include "lane/draw.h"

#include <pango/pangocairo.h>
#include <stdlib.h>
#include <string.h>

int lane_color_parse(lane_color *c, const char *hex)
{
    if (!hex || hex[0] != '#' || strlen(hex) != 7) return -1;
    char rs[3] = { hex[1], hex[2], 0 };
    char gs[3] = { hex[3], hex[4], 0 };
    char bs[3] = { hex[5], hex[6], 0 };
    char *end = NULL;
    long rv = strtol(rs, &end, 16);
    if (!end || *end) return -1;
    long gv = strtol(gs, &end, 16);
    if (!end || *end) return -1;
    long bv = strtol(bs, &end, 16);
    if (!end || *end) return -1;
    c->r = rv / 255.0;
    c->g = gv / 255.0;
    c->b = bv / 255.0;
    c->a = 1.0;
    return 0;
}

lane_color lane_color_rgba(double r, double g, double b, double a)
{
    lane_color c = { r, g, b, a };
    return c;
}

void lane_draw_setup_pango(lane_draw *d)
{
    PangoContext *ctx = pango_cairo_create_context(d->cr);
    d->layout = pango_layout_new(ctx);
    g_object_unref(ctx);
}

static void draw_reset_layout(lane_draw *d)
{
    if (!d->layout) return;
    pango_layout_set_width(d->layout, -1);
    pango_layout_set_wrap(d->layout, PANGO_WRAP_WORD);
    pango_layout_set_alignment(d->layout, PANGO_ALIGN_LEFT);
    pango_layout_set_attributes(d->layout, NULL);
}

int lane_draw_init_image(lane_draw *d, int w, int h)
{
    memset(d, 0, sizeof *d);
    d->w = w;
    d->h = h;
    d->surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    if (cairo_surface_status(d->surface) != CAIRO_STATUS_SUCCESS) return -1;
    d->cr = cairo_create(d->surface);
    if (cairo_status(d->cr) != CAIRO_STATUS_SUCCESS) return -1;
    cairo_set_antialias(d->cr, CAIRO_ANTIALIAS_DEFAULT);
    lane_draw_setup_pango(d);
    return 0;
}

int lane_draw_init_xcb(lane_draw *d, lane_xwin *w)
{
    memset(d, 0, sizeof *d);
    xcb_screen_t *s = w->screen;
    xcb_visualtype_t *visual = lane_xwin_visual(w);
    if (!visual) return -1;
    d->w = s->width_in_pixels;
    d->h = s->height_in_pixels;
    d->surface = cairo_xcb_surface_create(w->c, w->win, visual,
                                          s->width_in_pixels, s->height_in_pixels);
    if (cairo_surface_status(d->surface) != CAIRO_STATUS_SUCCESS) return -1;
    d->cr = cairo_create(d->surface);
    if (cairo_status(d->cr) != CAIRO_STATUS_SUCCESS) return -1;
    lane_draw_setup_pango(d);
    return 0;
}

void lane_draw_finish(lane_draw *d)
{
    if (d->layout) {
        g_object_unref(d->layout);
        d->layout = NULL;
    }
    if (d->cr) {
        cairo_destroy(d->cr);
        d->cr = NULL;
    }
    if (d->surface) {
        cairo_surface_destroy(d->surface);
        d->surface = NULL;
    }
}

void lane_draw_flush_xcb(lane_draw *d)
{
    cairo_surface_flush(d->surface);
}

int lane_draw_write_png(cairo_surface_t *surface, const char *path)
{
    if (!surface || !path) return -1;
    return cairo_surface_write_to_png(surface, path) == CAIRO_STATUS_SUCCESS
               ? 0
               : -1;
}

void lane_draw_clear(lane_draw *d, lane_color c)
{
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_set_operator(d->cr, CAIRO_OPERATOR_SOURCE);
    cairo_paint(d->cr);
    cairo_set_operator(d->cr, CAIRO_OPERATOR_OVER);
}

void lane_draw_rect(lane_draw *d, double x, double y, double w, double h, lane_color c)
{
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_rectangle(d->cr, x, y, w, h);
    cairo_fill(d->cr);
}

void lane_draw_rect_outline(lane_draw *d, double x, double y, double w, double h, lane_color c, double lw)
{
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_set_line_width(d->cr, lw);
    cairo_rectangle(d->cr, x + lw / 2, y + lw / 2, w - lw, h - lw);
    cairo_stroke(d->cr);
}

static void rounded_path(cairo_t *cr, double x, double y, double w, double h, double r)
{
    if (r * 2.0 > w) r = w / 2.0;
    if (r * 2.0 > h) r = h / 2.0;
    cairo_new_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -1.5707963267948966, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, 1.5707963267948966);
    cairo_arc(cr, x + r, y + h - r, r, 1.5707963267948966, 3.14159265358979323846);
    cairo_arc(cr, x + r, y + r, r, 3.14159265358979323846, 4.71238898038469);
    cairo_close_path(cr);
}

void lane_draw_rounded_rect(lane_draw *d, double x, double y, double w, double h, double r, lane_color c)
{
    cairo_save(d->cr);
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    rounded_path(d->cr, x, y, w, h, r);
    cairo_fill(d->cr);
    cairo_restore(d->cr);
}

void lane_draw_rounded_rect_outline(lane_draw *d, double x, double y, double w, double h, double r, lane_color c, double lw)
{
    cairo_save(d->cr);
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_set_line_width(d->cr, lw);
    rounded_path(d->cr, x, y, w, h, r);
    cairo_stroke(d->cr);
    cairo_restore(d->cr);
}

void lane_draw_line(lane_draw *d, double x1, double y1, double x2, double y2, lane_color c, double lw)
{
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_set_line_width(d->cr, lw);
    cairo_move_to(d->cr, x1, y1);
    cairo_line_to(d->cr, x2, y2);
    cairo_stroke(d->cr);
}

void lane_draw_surface(lane_draw *d, cairo_surface_t *s,
                       double x, double y, double dw, double dh)
{
    if (!s) return;
    double sw = (double)cairo_image_surface_get_width(s);
    double sh = (double)cairo_image_surface_get_height(s);
    if (sw < 1 || sh < 1) return;
    cairo_save(d->cr);
    cairo_translate(d->cr, x, y);
    cairo_scale(d->cr, dw / sw, dh / sh);
    cairo_set_source_surface(d->cr, s, 0, 0);
    cairo_set_operator(d->cr, CAIRO_OPERATOR_OVER);
    cairo_paint(d->cr);
    cairo_restore(d->cr);
}

void lane_draw_set_font(lane_draw *d, const char *font_desc)
{
    if (font_desc) {
        PangoFontDescription *fd = pango_font_description_from_string(font_desc);
        pango_layout_set_font_description(d->layout, fd);
        pango_font_description_free(fd);
    }
}

void lane_draw_text(lane_draw *d, double x, double y, const char *font_desc, lane_color c, const char *text)
{
    draw_reset_layout(d);
    lane_draw_set_font(d, font_desc);
    pango_layout_set_text(d->layout, text ? text : "", -1);
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_move_to(d->cr, x, y);
    pango_cairo_show_layout(d->cr, d->layout);
}

void lane_draw_text_extent(lane_draw *d, const char *font_desc, const char *text, double *w, double *h)
{
    draw_reset_layout(d);
    lane_draw_set_font(d, font_desc);
    pango_layout_set_text(d->layout, text ? text : "", -1);
    int pw = 0, ph = 0;
    pango_layout_get_pixel_size(d->layout, &pw, &ph);
    if (w) *w = pw;
    if (h) *h = ph;
}

void lane_draw_text_width(lane_draw *d, const char *font_desc, const char *text, double *w)
{
    lane_draw_text_extent(d, font_desc, text, w, NULL);
}

void lane_draw_text_ex(lane_draw *d, double x, double y, const char *font_desc,
                       lane_color c, const char *text, int markup,
                       double wrap_width)
{
    draw_reset_layout(d);
    lane_draw_set_font(d, font_desc);
    if (markup) {
        pango_layout_set_markup(d->layout, text ? text : "", -1);
    } else {
        pango_layout_set_text(d->layout, text ? text : "", -1);
    }
    if (wrap_width > 0) {
        pango_layout_set_width(d->layout,
                               (int)(wrap_width * PANGO_SCALE));
        pango_layout_set_wrap(d->layout, PANGO_WRAP_WORD_CHAR);
        pango_layout_set_alignment(d->layout, PANGO_ALIGN_LEFT);
    } else {
        pango_layout_set_width(d->layout, -1);
    }
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_move_to(d->cr, x, y);
    pango_cairo_show_layout(d->cr, d->layout);
}

void lane_draw_text_extent_ex(lane_draw *d, const char *font_desc,
                              const char *text, int markup,
                              double *w, double *h)
{
    draw_reset_layout(d);
    lane_draw_set_font(d, font_desc);
    if (markup) {
        pango_layout_set_markup(d->layout, text ? text : "", -1);
    } else {
        pango_layout_set_text(d->layout, text ? text : "", -1);
    }
    int pw = 0, ph = 0;
    pango_layout_get_pixel_size(d->layout, &pw, &ph);
    if (w) *w = pw;
    if (h) *h = ph;
}

void lane_draw_surface_tinted(lane_draw *d, cairo_surface_t *s,
                              double x, double y, double dw, double dh,
                              lane_color tint)
{
    if (!s) return;
    double sw = (double)cairo_image_surface_get_width(s);
    double sh = (double)cairo_image_surface_get_height(s);
    if (sw < 1 || sh < 1) return;
    cairo_save(d->cr);
    cairo_push_group(d->cr);
    cairo_translate(d->cr, x, y);
    cairo_scale(d->cr, dw / sw, dh / sh);
    cairo_set_source_surface(d->cr, s, 0, 0);
    cairo_set_operator(d->cr, CAIRO_OPERATOR_OVER);
    cairo_paint(d->cr);
    cairo_set_source_rgba(d->cr, tint.r, tint.g, tint.b, tint.a);
    cairo_set_operator(d->cr, CAIRO_OPERATOR_IN);
    cairo_paint(d->cr);
    cairo_pop_group_to_source(d->cr);
    cairo_set_operator(d->cr, CAIRO_OPERATOR_OVER);
    cairo_paint(d->cr);
    cairo_restore(d->cr);
}

void lane_draw_circle(lane_draw *d, double cx, double cy, double r, lane_color c)
{
    cairo_save(d->cr);
    cairo_set_source_rgba(d->cr, c.r, c.g, c.b, c.a);
    cairo_new_path(d->cr);
    cairo_arc(d->cr, cx, cy, r, 0, 2.0 * 3.14159265358979323846);
    cairo_fill(d->cr);
    cairo_restore(d->cr);
}

void lane_draw_circle_clip(lane_draw *d, double cx, double cy, double r)
{
    cairo_new_path(d->cr);
    cairo_arc(d->cr, cx, cy, r, 0, 2.0 * 3.14159265358979323846);
    cairo_clip(d->cr);
}

cairo_surface_t *lane_draw_load_png(const char *path)
{
    if (!path) return NULL;
    cairo_surface_t *s = cairo_image_surface_create_from_png(path);
    if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(s);
        return NULL;
    }
    return s;
}

typedef struct {
    char *out;
    size_t cap, len;
} lane_text_buf;

static int lane_text_put(lane_text_buf *b, const char *s, size_t n)
{
    if (b->len + n >= b->cap) return -1;
    memcpy(b->out + b->len, s, n);
    b->len += n;
    b->out[b->len] = '\0';
    return 0;
}

static int lane_text_puts(lane_text_buf *b, const char *s)
{
    return lane_text_put(b, s, strlen(s));
}

int lane_draw_escape(const char *text, char *out, size_t outsz)
{
    if (!out || outsz == 0) return -1;
    out[0] = '\0';
    lane_text_buf b = { out, outsz, 0 };
    if (!text) return 0;
    for (size_t i = 0; text[i]; i++) {
        const char *replacement = NULL;
        if (text[i] == '&') replacement = "&amp;";
        else if (text[i] == '<') replacement = "&lt;";
        else if (text[i] == '>') replacement = "&gt;";
        if (replacement) {
            if (lane_text_puts(&b, replacement) != 0) return -1;
        } else if (lane_text_put(&b, &text[i], 1) != 0) {
            return -1;
        }
    }
    return 0;
}

typedef struct {
    const char *name;
    const char *value;
} lane_html_entity;

static const lane_html_entity lane_html_entity_table[] = {
    { "middot", "\xC2\xB7" }, { "times", "\xC3\x97" },
    { "divide", "\xC3\xB7" }, { "nbsp", "\xC2\xA0" },
    { "deg", "\xC2\xB0" }, { "plusmn", "\xC2\xB1" },
    { "micro", "\xC2\xB5" }, { "para", "\xC2\xB6" },
    { "sect", "\xC2\xA7" }, { "copy", "\xC2\xA9" },
    { "reg", "\xC2\xAE" }, { "trade", "\xE2\x84\xA2" },
    { "euro", "\xE2\x82\xAC" }, { "pound", "\xC2\xA3" },
    { "yen", "\xC2\xA5" }, { "cent", "\xC2\xA2" },
    { "larr", "\xE2\x86\x90" }, { "rarr", "\xE2\x86\x92" },
    { "uarr", "\xE2\x86\x91" }, { "darr", "\xE2\x86\x93" },
    { "harr", "\xE2\x86\x94" }, { "mdash", "\xE2\x80\x94" },
    { "ndash", "\xE2\x80\x93" }, { "hellip", "\xE2\x80\xA6" },
    { "lsquo", "\xE2\x80\x98" }, { "rsquo", "\xE2\x80\x99" },
    { "ldquo", "\xE2\x80\x9C" }, { "rdquo", "\xE2\x80\x9D" },
    { "laquo", "\xC2\xAB" }, { "raquo", "\xC2\xBB" },
    { "bullet", "\xE2\x80\xA2" }, { "prime", "\xE2\x80\xB2" },
    { "Prime", "\xE2\x80\xB3" }, { "infin", "\xE2\x88\x9E" },
    { "ne", "\xE2\x89\xA0" }, { "le", "\xE2\x89\xA4" },
    { "ge", "\xE2\x89\xA5" }, { "check", "\xE2\x9C\x93" },
    { "cross", "\xE2\x9C\x97" }, { "star", "\xE2\x98\x85" },
    { "heart", "\xE2\x99\xA5" }, { "alpha", "\xCE\xB1" },
    { "beta", "\xCE\xB2" }, { "gamma", "\xCE\xB3" },
    { "delta", "\xCE\xB4" }, { "pi", "\xCF\x80" },
    { "mu", "\xCE\xBC" }, { "omega", "\xCF\x89" },
    { "Omega", "\xCE\xA9" }
};

static const char *lane_html_entity_value(const char *name, size_t len)
{
    for (size_t i = 0;
         i < sizeof lane_html_entity_table / sizeof lane_html_entity_table[0];
         i++) {
        if (strlen(lane_html_entity_table[i].name) == len &&
            memcmp(lane_html_entity_table[i].name, name, len) == 0)
            return lane_html_entity_table[i].value;
    }
    return NULL;
}

int lane_draw_html_entities(const char *text, char *out, size_t outsz)
{
    if (!out || outsz == 0) return -1;
    out[0] = '\0';
    lane_text_buf b = { out, outsz, 0 };
    if (!text) return 0;
    size_t i = 0;
    while (text[i]) {
        if (text[i] == '&') {
            const char *semi = strchr(text + i + 1, ';');
            if (semi && (size_t)(semi - (text + i + 1)) < 32) {
                size_t len = (size_t)(semi - (text + i + 1));
                const char *value = lane_html_entity_value(text + i + 1, len);
                if (value) {
                    if (lane_text_puts(&b, value) != 0) return -1;
                    i = (size_t)(semi - text) + 1;
                    continue;
                }
            }
        }
        if (lane_text_put(&b, &text[i], 1) != 0) return -1;
        i++;
    }
    return 0;
}
