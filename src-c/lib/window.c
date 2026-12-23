#include "lane/window.h"
#include "lane/log.h"
#include "lane/xdnd.h"

#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xcb/xcb_icccm.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-names.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#ifndef XCB_SHAPE_SO_SET
#define XCB_SHAPE_SO_SET 0
#endif
#ifndef XCB_SHAPE_SK_BOUNDING
#define XCB_SHAPE_SK_BOUNDING 0
#endif
#ifndef XCB_SHAPE_SK_INPUT
#define XCB_SHAPE_SK_INPUT 2
#endif
#ifndef XCB_CLIP_ORDERING_UNSORTED
#define XCB_CLIP_ORDERING_UNSORTED 0
#endif

#define LANE_WIN_MAX_DAMAGE 256

struct lane_win {
    lane_server *srv;
    xcb_connection_t *c;
    xcb_window_t id;
    xcb_window_t xcb_parent;

    lane_win_kind kind;
    int override;
    int focusable;
    int x, y, w, h;
    int destroyed;
    int disable_q_close;

    lane_draw d_x;
    lane_draw d_img;
    cairo_surface_t *img_surf;

    lane_widget *root;
    lane_widget *hover;
    lane_widget *active;
    lane_widget *focus_widget;
    cairo_surface_t *overlay;
    double overlay_x, overlay_y, overlay_alpha;
    lane_win_interceptor_fn click_interceptor;
    void *interceptor_ud;

    lane_rect damage[LANE_WIN_MAX_DAMAGE];
    int ndamage;
    int force_redraw;

    lane_win_opts opts;

    xcb_window_t prev_focus;
    int ewmh_mode;
    int ewmh_checked;

    struct xkb_context *xkb_ctx;
    struct xkb_keymap *xkb_map;
    struct xkb_state *xkb_state;
};

typedef void (*xcb_shape_rectangles_fn)(xcb_connection_t *, uint8_t,
                                        uint8_t, uint8_t, xcb_window_t,
                                        int16_t, int16_t, uint32_t,
                                        const xcb_rectangle_t *);
typedef void (*xcb_shape_mask_fn)(xcb_connection_t *, uint8_t, uint8_t,
                                  xcb_window_t, int16_t, int16_t,
                                  xcb_pixmap_t);
typedef void (*xcb_shape_combine_fn)(xcb_connection_t *, uint8_t, uint8_t,
                                     uint8_t, xcb_window_t, int16_t, int16_t,
                                     xcb_window_t);
typedef void (*xcb_shape_offset_fn)(xcb_connection_t *, uint8_t,
                                    xcb_window_t, int16_t, int16_t);

static void *win_shape_symbol(const char *name)
{
    static void *so;
    static int resolved;
    if (!resolved) {
        resolved = 1;
        so = dlopen("libxcb-shape.so.0", RTLD_LAZY);
    }
    return so ? dlsym(so, name) : NULL;
}

static void win_shape_rects(lane_win *w, uint8_t kind,
                            const xcb_rectangle_t *rects, int n)
{
    static int warned;
    xcb_shape_rectangles_fn fn =
        (xcb_shape_rectangles_fn)win_shape_symbol("xcb_shape_rectangles");
    if (!fn && !warned) {
        warned = 1;
        LANE_LOGW("window",
                  "libxcb-shape no disponible: shape ignorado");
    }
    if (!fn || !w || w->destroyed) return;
    fn(w->c, XCB_SHAPE_SO_SET, kind, XCB_CLIP_ORDERING_UNSORTED, w->id, 0,
       0, (uint32_t)n, rects);
}

static void win_sync(lane_win *w)
{
    xcb_get_input_focus_cookie_t ck = xcb_get_input_focus(w->c);
    free(xcb_get_input_focus_reply(w->c, ck, NULL));
}

lane_win *lane_win_new(lane_server *s, const lane_win_opts *opts)
{
    if (!s || !opts) return NULL;
    lane_win *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->srv = s;
    w->c = lane_server_conn(s);
    w->opts = *opts;
    w->kind = opts->kind;
    w->x = opts->x;
    w->y = opts->y;
    w->disable_q_close = opts->disable_q_close;

    xcb_screen_t *scr = lane_server_screen(s);
    int sw = scr->width_in_pixels, sh = scr->height_in_pixels;

    w->w = opts->w > 0 ? opts->w : (opts->on_measure ? opts->w : 400);
    w->h = opts->h > 0 ? opts->h : (opts->on_measure ? opts->h : 300);
    if (opts->w <= 0 || opts->h <= 0) {
        int mw = 200, mh = 100;
        if (opts->on_measure)
            opts->on_measure(w, &mw, &mh, opts->ud);
        if (opts->w <= 0) w->w = mw;
        if (opts->h <= 0) w->h = mh;
    }
    if (opts->aspect > 0) {
        if (opts->w > 0 && opts->h <= 0)
            w->h = (int)(w->w / opts->aspect);
        else if (opts->h > 0 && opts->w <= 0)
            w->w = (int)(w->h * opts->aspect);
    }
    if (opts->min_w > 0 && w->w < opts->min_w) w->w = opts->min_w;
    if (opts->min_h > 0 && w->h < opts->min_h) w->h = opts->min_h;
    if (opts->max_w > 0 && w->w > opts->max_w) w->w = opts->max_w;
    if (opts->max_h > 0 && w->h > opts->max_h) w->h = opts->max_h;

    if (opts->x == LANE_WIN_POS_CENTER)
        w->x = (sw - w->w) / 2;
    if (opts->y == LANE_WIN_POS_CENTER)
        w->y = (sh - w->h) / 2;
    if (opts->x < 0) w->x = 0;
    if (opts->y < 0) w->y = 0;

    int is_child = opts->kind == LANE_WIN_CHILD && opts->parent != NULL;
    int is_transient =
        opts->kind == LANE_WIN_TRANSIENT && opts->parent != NULL;
    int override = opts->override_redirect;
    if (override < 0)
        override = opts->kind == LANE_WIN_MENU ||
                   opts->kind == LANE_WIN_DESKTOP || is_child;
    w->override = override;
    w->focusable = !override && opts->kind != LANE_WIN_DOCK &&
                   opts->kind != LANE_WIN_DESKTOP;
    w->xcb_parent = is_child ? opts->parent->id : scr->root;

    uint32_t event_mask = opts->event_mask;
    if (!event_mask)
        event_mask = XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_KEY_PRESS |
                     XCB_EVENT_MASK_KEY_RELEASE |
                     XCB_EVENT_MASK_BUTTON_PRESS |
                     XCB_EVENT_MASK_BUTTON_RELEASE |
                     XCB_EVENT_MASK_POINTER_MOTION |
                     XCB_EVENT_MASK_ENTER_WINDOW |
                     XCB_EVENT_MASK_LEAVE_WINDOW |
                     XCB_EVENT_MASK_STRUCTURE_NOTIFY |
                     XCB_EVENT_MASK_PROPERTY_CHANGE |
                     XCB_EVENT_MASK_FOCUS_CHANGE;

    w->id = xcb_generate_id(w->c);
    uint32_t mask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
    uint32_t vals[3] = { scr->black_pixel, event_mask, 0 };
    if (override) {
        mask |= XCB_CW_OVERRIDE_REDIRECT;
        vals[0] = scr->black_pixel;
        vals[1] = 1;
        vals[2] = event_mask;
        uint32_t ordered[3] = { vals[0], vals[1], vals[2] };
        xcb_create_window(w->c, XCB_COPY_FROM_PARENT, w->id,
                          w->xcb_parent, w->x, w->y, w->w, w->h, 2,
                          XCB_WINDOW_CLASS_INPUT_OUTPUT, scr->root_visual,
                          mask, ordered);
    } else {
        xcb_create_window(w->c, XCB_COPY_FROM_PARENT, w->id,
                          w->xcb_parent, w->x, w->y, w->w, w->h, 2,
                          XCB_WINDOW_CLASS_INPUT_OUTPUT, scr->root_visual,
                          mask, vals);
    }

    xcb_size_hints_t hints;
    memset(&hints, 0, sizeof hints);
    int hints_flags = 0;
    if (opts->min_w > 0 || opts->min_h > 0) {
        hints_flags |= XCB_ICCCM_SIZE_HINT_P_MIN_SIZE;
        hints.min_width = opts->min_w;
        hints.min_height = opts->min_h;
    }
    if (opts->max_w > 0 || opts->max_h > 0) {
        hints_flags |= XCB_ICCCM_SIZE_HINT_P_MAX_SIZE;
        hints.max_width = opts->max_w;
        hints.max_height = opts->max_h;
    }
    hints.flags = hints_flags;
    if (hints_flags)
        xcb_icccm_set_wm_normal_hints(w->c, w->id, &hints);

    xcb_icccm_wm_hints_t wmh;
    memset(&wmh, 0, sizeof wmh);
    wmh.flags = XCB_ICCCM_WM_HINT_INPUT;
    wmh.input = opts->kind != LANE_WIN_DESKTOP;
    xcb_icccm_set_wm_hints(w->c, w->id, &wmh);

    const char *instance =
        opts->app_name ? opts->app_name : "lanetk";
    const char *cls = opts->class_name ? opts->class_name : "LaneTK";
    {
        size_t li = strlen(instance), lc = strlen(cls);
        char *both = malloc(li + lc + 2);
        if (both) {
            memcpy(both, instance, li);
            both[li] = '\0';
            memcpy(both + li + 1, cls, lc + 1);
            xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id,
                                XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 8,
                                (uint32_t)(li + lc + 2), both);
            free(both);
        }
    }

    if ((is_child || is_transient) && opts->parent) {
        xcb_atom_t tr = lane_server_atom(s, "WM_TRANSIENT_FOR");
        if (tr != XCB_ATOM_NONE) {
            uint32_t pid = opts->parent->id;
            xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id, tr,
                                XCB_ATOM_WINDOW, 32, 1, &pid);
        }
    }

    if (opts->kind != LANE_WIN_CHILD) {
        static const char *type_names[] = {
            "_NET_WM_WINDOW_TYPE_NORMAL", "_NET_WM_WINDOW_TYPE_DOCK",
            "_NET_WM_WINDOW_TYPE_DIALOG", "_NET_WM_WINDOW_TYPE_MENU",
            "_NET_WM_WINDOW_TYPE_DESKTOP",
        };
        if (opts->kind >= 0 && opts->kind <= 4) {
            xcb_atom_t t_type = lane_server_atom(s, "_NET_WM_WINDOW_TYPE");
            xcb_atom_t t_val = lane_server_atom(s, type_names[opts->kind]);
            if (t_type != XCB_ATOM_NONE && t_val != XCB_ATOM_NONE) {
                uint32_t v = t_val;
                xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id,
                                    t_type, XCB_ATOM_ATOM, 32, 1, &v);
            }
        }
    }

    if (opts->title) {
        xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id,
                            lane_server_atom(s, "_NET_WM_NAME"),
                            lane_server_atom(s, "UTF8_STRING"), 8,
                            (uint32_t)strlen(opts->title), opts->title);
        xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id,
                            XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8,
                            (uint32_t)strlen(opts->title), opts->title);
    }

    {
        xcb_atom_t proto = lane_server_atom(s, "WM_PROTOCOLS");
        xcb_atom_t del = lane_server_atom(s, "WM_DELETE_WINDOW");
        xcb_atom_t takef = lane_server_atom(s, "WM_TAKE_FOCUS");
        if (proto != XCB_ATOM_NONE && del != XCB_ATOM_NONE) {
            xcb_atom_t pv[2] = { del, takef };
            int np = (w->focusable && takef != XCB_ATOM_NONE) ? 2 : 1;
            xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id, proto,
                                XCB_ATOM_ATOM, 32, (uint32_t)np, pv);
        }
    }

    if (opts->strut_left || opts->strut_right || opts->strut_top ||
        opts->strut_bottom) {
        long l = opts->strut_left, r = opts->strut_right;
        long t = opts->strut_top, b = opts->strut_bottom;
        long simple[4] = { l, r, t, b };
        long partial[12] = { l, r, t, b,
                             0, sh - 1, 0, sh - 1,
                             0, sw - 1, 0, sw - 1 };
        xcb_atom_t st = lane_server_atom(s, "_NET_WM_STRUT");
        xcb_atom_t stp = lane_server_atom(s, "_NET_WM_STRUT_PARTIAL");
        xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id, st,
                            XCB_ATOM_CARDINAL, 32, 4, simple);
        if (stp != XCB_ATOM_NONE)
            xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id, stp,
                                XCB_ATOM_CARDINAL, 32, 12, partial);
    }

    if (opts->initial_mask_hidden) {
        xcb_rectangle_t none = { 0, 0, 0, 0 };
        win_shape_rects(w, XCB_SHAPE_SK_BOUNDING, &none, 1);
        win_shape_rects(w, XCB_SHAPE_SK_INPUT, &none, 1);
    }

    xcb_map_window(w->c, w->id);
    win_sync(w);

    xcb_visualtype_t *visual = lane_server_visual(s);
    if (visual) {
        w->d_x.surface = cairo_xcb_surface_create(w->c, w->id, visual,
                                                  w->w, w->h);
        w->d_x.cr = cairo_create(w->d_x.surface);
        w->d_x.w = w->w;
        w->d_x.h = w->h;
        lane_draw_setup_pango(&w->d_x);
        w->d_img.surface = cairo_image_surface_create(
            CAIRO_FORMAT_RGB24, w->w, w->h);
        w->d_img.cr = cairo_create(w->d_img.surface);
        w->d_img.w = w->w;
        w->d_img.h = w->h;
        lane_draw_setup_pango(&w->d_img);
    }
    w->img_surf = w->d_img.surface;

    w->force_redraw = 1;
    if (w->opts.on_draw || w->root)
        lane_win_draw(w);

    lane_server_add_window(s, w);
    return w;
}

static void win_shutdown(lane_win *w)
{
    if (w->destroyed) return;
    w->destroyed = 1;
    if (w->overlay) {
        cairo_surface_destroy(w->overlay);
        w->overlay = NULL;
    }
    xcb_ungrab_pointer(w->c, XCB_CURRENT_TIME);
    lane_server_remove_window(w->srv, w);
    lane_draw_finish(&w->d_x);
    lane_draw_finish(&w->d_img);
    xcb_destroy_window(w->c, w->id);
    xcb_flush(w->c);
    if (w->xkb_state) xkb_state_unref(w->xkb_state);
    if (w->xkb_map) xkb_keymap_unref(w->xkb_map);
    if (w->xkb_ctx) xkb_context_unref(w->xkb_ctx);
    if (w->opts.parent) {
        lane_win_set_input_focus(w->opts.parent);
    } else if (w->prev_focus) {
        xcb_set_input_focus(w->c, XCB_INPUT_FOCUS_POINTER_ROOT,
                            w->prev_focus, XCB_CURRENT_TIME);
        xcb_flush(w->c);
    }
}

void lane_win_free(lane_win *w)
{
    if (!w) return;
    win_shutdown(w);
    free(w);
}

xcb_window_t lane_win_id(const lane_win *w) { return w ? w->id : XCB_NONE; }
lane_server *lane_win_server(const lane_win *w) { return w ? w->srv : NULL; }
xcb_connection_t *lane_win_conn(const lane_win *w) { return w ? w->c : NULL; }
int lane_win_is_destroyed(const lane_win *w) { return w ? w->destroyed : 1; }

void lane_win_geometry(const lane_win *w, int *x, int *y, int *ow, int *oh)
{
    if (!w) return;
    if (x) *x = w->x;
    if (y) *y = w->y;
    if (ow) *ow = w->w;
    if (oh) *oh = w->h;
}

void lane_win_set_root(lane_win *w, lane_widget *root)
{
    if (!w) return;
    w->root = root;
    if (root) lane_widget_set_window(root, w);
    lane_win_relayout(w);
    w->force_redraw = 1;
    w->ndamage = 0;
    lane_win_draw(w);
}

void lane_win_set_click_interceptor(lane_win *w, lane_win_interceptor_fn fn,
                                    void *ud)
{
    if (!w) return;
    w->click_interceptor = fn;
    w->interceptor_ud = ud;
}

void lane_win_add_damage(lane_win *w, double x0, double y0, double x1,
                         double y1)
{
    if (!w || w->destroyed) return;
    if (w->ndamage >= LANE_WIN_MAX_DAMAGE) {
        w->force_redraw = 1;
        return;
    }
    w->damage[w->ndamage].x = (short)x0;
    w->damage[w->ndamage].y = (short)y0;
    w->damage[w->ndamage].w = (unsigned short)(x1 - x0);
    w->damage[w->ndamage].h = (unsigned short)(y1 - y0);
    w->ndamage++;
}

void lane_win_damage_all(lane_win *w)
{
    if (!w) return;
    w->force_redraw = 1;
    w->ndamage = 0;
}

void lane_win_move(lane_win *w, int x, int y)
{
    if (!w || w->destroyed || (x == w->x && y == w->y)) return;
    w->x = x;
    w->y = y;
    uint32_t vals[2] = { (uint32_t)x, (uint32_t)y };
    xcb_configure_window(w->c, w->id,
                         XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y, vals);
    xcb_flush(w->c);
}

void lane_win_move_by(lane_win *w, int dx, int dy)
{
    if (!w || w->destroyed) return;
    lane_win_move(w, w->x + dx, w->y + dy);
}

void lane_win_set_title(lane_win *w, const char *title)
{
    if (!w || !title) return;
    xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id,
                        lane_server_atom(w->srv, "_NET_WM_NAME"),
                        lane_server_atom(w->srv, "UTF8_STRING"), 8,
                        (uint32_t)strlen(title), title);
    xcb_change_property(w->c, XCB_PROP_MODE_REPLACE, w->id, XCB_ATOM_WM_NAME,
                        XCB_ATOM_STRING, 8, (uint32_t)strlen(title), title);
    xcb_flush(w->c);
}

int lane_win_ewmh_wm_present(lane_win *w)
{
    if (!w) return 0;
    if (w->ewmh_checked) return w->ewmh_mode;
    xcb_atom_t chk =
        lane_server_atom(w->srv, "_NET_SUPPORTING_WM_CHECK");
    w->ewmh_mode = 0;
    if (chk != XCB_ATOM_NONE) {
        xcb_get_property_cookie_t ck = xcb_get_property(
            w->c, 0, lane_server_root(w->srv), chk, XCB_ATOM_WINDOW, 0, 1);
        xcb_get_property_reply_t *r =
            xcb_get_property_reply(w->c, ck, NULL);
        if (r && xcb_get_property_value_length(r) >= 4) {
            const uint32_t *v = xcb_get_property_value(r);
            w->ewmh_mode = v[0] != 0;
        }
        free(r);
    }
    w->ewmh_checked = 1;
    return w->ewmh_mode;
}

void lane_win_set_input_focus(lane_win *w)
{
    if (!w || w->destroyed || !w->focusable) return;
    if (!w->prev_focus) {
        xcb_get_input_focus_cookie_t ck = xcb_get_input_focus(w->c);
        xcb_get_input_focus_reply_t *r =
            xcb_get_input_focus_reply(w->c, ck, NULL);
        w->prev_focus = r ? r->focus : XCB_NONE;
        free(r);
    }
    if (!w->opts.parent && lane_win_ewmh_wm_present(w)) {
        xcb_atom_t act = lane_server_atom(w->srv, "_NET_ACTIVE_WINDOW");
        if (act != XCB_ATOM_NONE) {
            xcb_client_message_event_t ev;
            memset(&ev, 0, sizeof ev);
            ev.response_type = XCB_CLIENT_MESSAGE;
            ev.format = 32;
            ev.window = w->id;
            ev.type = act;
            ev.data.data32[0] = 1;
            ev.data.data32[1] = 0;
            ev.data.data32[2] = 0;
            xcb_send_event(w->c, 0, lane_server_root(w->srv),
                           XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT |
                               XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                           (const char *)&ev);
            xcb_flush(w->c);
            return;
        }
    }
    xcb_set_input_focus(w->c, XCB_INPUT_FOCUS_POINTER_ROOT, w->id,
                        XCB_CURRENT_TIME);
    xcb_flush(w->c);
}

void lane_win_restore_input_focus(lane_win *w)
{
    if (!w) return;
    if (w->prev_focus) {
        xcb_set_input_focus(w->c, XCB_INPUT_FOCUS_POINTER_ROOT,
                            w->prev_focus, XCB_CURRENT_TIME);
        w->prev_focus = XCB_NONE;
    } else {
        xcb_set_input_focus(w->c, XCB_INPUT_FOCUS_POINTER_ROOT,
                            lane_server_root(w->srv), XCB_CURRENT_TIME);
    }
    xcb_flush(w->c);
}

void lane_win_restore_parent_focus(lane_win *w)
{
    if (w && w->opts.parent) lane_win_set_input_focus(w->opts.parent);
}

void lane_win_set_focus_widget(lane_win *w, lane_widget *widget)
{
    if (!w || w->focus_widget == widget) return;
    if (w->focus_widget) lane_widget_set_focused(w->focus_widget, 0);
    w->focus_widget = widget;
    if (widget) lane_widget_set_focused(widget, 1);
}

void lane_win_clear_focus_widget(lane_win *w)
{
    lane_win_set_focus_widget(w, NULL);
}

void lane_win_set_overlay(lane_win *w, cairo_surface_t *surface,
                          double x, double y, double alpha)
{
    if (!w || w->destroyed) return;
    if (w->overlay) cairo_surface_destroy(w->overlay);
    w->overlay = surface ? cairo_surface_reference(surface) : NULL;
    w->overlay_x = x;
    w->overlay_y = y;
    w->overlay_alpha = alpha;
    if (surface) {
        int sw = cairo_image_surface_get_width(surface);
        int sh = cairo_image_surface_get_height(surface);
        if (sw > 0 && sh > 0)
            lane_win_add_damage(w, x, y, x + sw, y + sh);
    }
}

void lane_win_clear_overlay(lane_win *w)
{
    if (!w) return;
    if (w->overlay) {
        cairo_surface_destroy(w->overlay);
        w->overlay = NULL;
    }
    lane_win_damage_all(w);
}

void lane_win_set_overlay_alpha(lane_win *w, double alpha)
{
    if (!w || !w->overlay) return;
    w->overlay_alpha = alpha;
    int sw = cairo_image_surface_get_width(w->overlay);
    int sh = cairo_image_surface_get_height(w->overlay);
    if (sw > 0 && sh > 0)
        lane_win_add_damage(w, w->overlay_x, w->overlay_y,
                            w->overlay_x + sw, w->overlay_y + sh);
}

double lane_win_damage_union_ratio(const lane_win *w)
{
    if (!w || w->ndamage == 0 || w->w <= 0 || w->h <= 0) return 0;
    if (w->ndamage == 1) {
        const lane_rect *r = &w->damage[0];
        return ((double)r->w * (double)r->h) / ((double)w->w * w->h);
    }

    enum { GRID = 16 };
    int cells[GRID][GRID] = {{0}};
    int covered = 0;
    double gw = (double)w->w / GRID;
    double gh = (double)w->h / GRID;
    for (int i = 0; i < w->ndamage; i++) {
        const lane_rect *r = &w->damage[i];
        if (r->w == 0 || r->h == 0) continue;
        int c0 = (int)floor(r->x / gw);
        int c1 = (int)floor((r->x + r->w - 1) / gw);
        int r0 = (int)floor(r->y / gh);
        int r1 = (int)floor((r->y + r->h - 1) / gh);
        if (c0 < 0) c0 = 0;
        if (r0 < 0) r0 = 0;
        if (c1 >= GRID) c1 = GRID - 1;
        if (r1 >= GRID) r1 = GRID - 1;
        for (int cy = r0; cy <= r1; cy++)
            for (int cx = c0; cx <= c1; cx++)
                if (!cells[cy][cx]) {
                    cells[cy][cx] = 1;
                    covered++;
                }
    }
    return (double)covered / (GRID * GRID);
}

int lane_win_damage_covers_most(const lane_win *w)
{
    if (!w) return 0;
    if (w->force_redraw || w->overlay) return 1;
    if (w->ndamage == 0) return 0;
    return lane_win_damage_union_ratio(w) > 0.8;
}

void lane_win_run(lane_win *w)
{
    if (w && w->srv) lane_server_run(w->srv);
}

void lane_win_close(lane_win *w, const char *reason)
{
    if (!w || w->destroyed) return;
    (void)reason;
    if (w->opts.on_close) w->opts.on_close(w, w->opts.ud);
    win_shutdown(w);
}

void lane_win_shape_rectangles(lane_win *w, int kind,
                               const xcb_rectangle_t *rects, int n)
{
    win_shape_rects(w, (uint8_t)kind, rects, n);
}

void lane_win_shape_rounded(lane_win *w, double radius, int pass_input)
{
    if (!w || w->destroyed) return;
    int iw = w->w, ih = w->h;
    int r = (int)radius;
    if (r > ih / 2) r = ih / 2;
    if (r > iw / 2) r = iw / 2;
    if (r <= 0) {
        xcb_rectangle_t full = { 0, 0, (uint16_t)iw, (uint16_t)ih };
        win_shape_rects(w, XCB_SHAPE_SK_BOUNDING, &full, 1);
    } else {
        int cap = 2 * r + 3;
        xcb_rectangle_t *rects = malloc((size_t)cap * sizeof *rects);
        if (!rects) return;
        int n = 0;
        int r2 = r * r;
        for (int y = 0; y < r && n < cap; y++) {
            int dy = r - y - 1;
            int sq = r2 - dy * dy;
            int dx = sq > 0 ? r - (int)(sizeof(sq) * 0 + r2 - dy * dy
                                        ? 0
                                        : 0)
                            : 0;
            (void)dx;
            double d = r - sqrt((double)r2 - (double)(dy * dy));
            int cut = (int)(d + 0.5);
            if (cut < 0) cut = 0;
            rects[n].x = (short)cut;
            rects[n].y = (short)y;
            rects[n].width = (uint16_t)(iw - 2 * cut);
            rects[n].height = 1;
            n++;
        }
        int flat_h = ih - 2 * r;
        if (flat_h > 0 && n < cap) {
            rects[n].x = 0;
            rects[n].y = (short)r;
            rects[n].width = (uint16_t)iw;
            rects[n].height = (uint16_t)flat_h;
            n++;
        }
        for (int y = ih - r; y < ih && n < cap; y++) {
            int dy = y - (ih - r);
            double d = r - sqrt((double)r2 - (double)(dy * dy));
            int cut = (int)(d + 0.5);
            if (cut < 0) cut = 0;
            rects[n].x = (short)cut;
            rects[n].y = (short)y;
            rects[n].width = (uint16_t)(iw - 2 * cut);
            rects[n].height = 1;
            n++;
        }
        win_shape_rects(w, XCB_SHAPE_SK_BOUNDING, rects, n);
        free(rects);
    }
    if (pass_input == 1) {
        xcb_rectangle_t none = { 0, 0, 0, 0 };
        win_shape_rects(w, XCB_SHAPE_SK_INPUT, &none, 1);
    } else if (pass_input == 2) {
        int r2i = (int)radius;
        if (r2i > ih / 2) r2i = ih / 2;
        if (r2i > iw / 2) r2i = iw / 2;
        if (r2i <= 0) {
            xcb_rectangle_t full = { 0, 0, (uint16_t)iw, (uint16_t)ih };
            win_shape_rects(w, XCB_SHAPE_SK_INPUT, &full, 1);
        } else {
            int cap2 = 2 * r2i + 3;
            xcb_rectangle_t *rects2 = malloc((size_t)cap2 * sizeof *rects2);
            if (rects2) {
                int n2 = 0;
                int rr2 = r2i * r2i;
                for (int y = 0; y < r2i && n2 < cap2; y++) {
                    int dy = r2i - y - 1;
                    int sq = rr2 - dy * dy;
                    int cut = sq > 0
                                  ? r2i - (int)(sqrt((double)sq) + 0.5)
                                  : 0;
                    if (cut < 0) cut = 0;
                    rects2[n2].x = (short)cut;
                    rects2[n2].y = (short)y;
                    rects2[n2].width = (uint16_t)(iw - 2 * cut);
                    rects2[n2].height = 1;
                    n2++;
                }
                int flat2 = ih - 2 * r2i;
                if (flat2 > 0 && n2 < cap2) {
                    rects2[n2].x = 0;
                    rects2[n2].y = (short)r2i;
                    rects2[n2].width = (uint16_t)iw;
                    rects2[n2].height = (uint16_t)flat2;
                    n2++;
                }
                for (int y = ih - r2i; y < ih && n2 < cap2; y++) {
                    int dy = y - (ih - r2i);
                    int sq = rr2 - dy * dy;
                    int cut = sq > 0
                                  ? r2i - (int)(sqrt((double)sq) + 0.5)
                                  : 0;
                    if (cut < 0) cut = 0;
                    rects2[n2].x = (short)cut;
                    rects2[n2].y = (short)y;
                    rects2[n2].width = (uint16_t)(iw - 2 * cut);
                    rects2[n2].height = 1;
                    n2++;
                }
                win_shape_rects(w, XCB_SHAPE_SK_INPUT, rects2, n2);
                free(rects2);
            }
        }
    }
    xcb_flush(w->c);
}

void lane_win_shape_clear(lane_win *w, int kind)
{
    if (!w || w->destroyed) return;
    win_shape_rects(w, (uint8_t)kind, NULL, 0);
    xcb_flush(w->c);
}

void lane_win_shape_mask(lane_win *w, xcb_pixmap_t pixmap, int x, int y)
{
    if (!w || w->destroyed) return;
    xcb_shape_mask_fn fn =
        (xcb_shape_mask_fn)win_shape_symbol("xcb_shape_mask");
    if (!fn) return;
    fn(w->c, XCB_SHAPE_SO_SET, XCB_SHAPE_SK_BOUNDING, w->id,
       (int16_t)x, (int16_t)y, pixmap);
    xcb_flush(w->c);
}

void lane_win_shape_combine(lane_win *dst, lane_win *src,
                            int x, int y)
{
    if (!dst || !src || dst->destroyed || src->destroyed) return;
    xcb_shape_combine_fn fn =
        (xcb_shape_combine_fn)win_shape_symbol("xcb_shape_combine");
    if (!fn) return;
    fn(dst->c, XCB_SHAPE_SO_SET, XCB_SHAPE_SK_BOUNDING,
       XCB_SHAPE_SK_BOUNDING, dst->id, (int16_t)x, (int16_t)y, src->id);
    xcb_flush(dst->c);
}

void lane_win_shape_offset(lane_win *w, int x, int y, int kind)
{
    if (!w || w->destroyed) return;
    xcb_shape_offset_fn fn =
        (xcb_shape_offset_fn)win_shape_symbol("xcb_shape_offset");
    if (!fn) return;
    fn(w->c, (uint8_t)kind, w->id, (int16_t)x, (int16_t)y);
    xcb_flush(w->c);
}

void lane_win_grab_pointer(lane_win *w)
{
    if (!w || w->destroyed) return;
    xcb_grab_pointer_reply_t *r = NULL;
    xcb_grab_pointer_cookie_t ck = xcb_grab_pointer(
        w->c, 0, w->id,
        XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE |
            XCB_EVENT_MASK_POINTER_MOTION,
        XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC, XCB_NONE, XCB_NONE,
        XCB_CURRENT_TIME);
    r = xcb_grab_pointer_reply(w->c, ck, NULL);
    free(r);
    xcb_flush(w->c);
}

void lane_win_ungrab_pointer(lane_win *w)
{
    if (!w) return;
    xcb_ungrab_pointer(w->c, XCB_CURRENT_TIME);
    xcb_flush(w->c);
}

int lane_win_query_pointer(lane_win *w, int *x, int *y)
{
    if (!w) return -1;
    xcb_query_pointer_cookie_t ck = xcb_query_pointer(w->c, w->id);
    xcb_query_pointer_reply_t *r = xcb_query_pointer_reply(w->c, ck, NULL);
    if (!r) return -1;
    if (x) *x = r->win_x;
    if (y) *y = r->win_y;
    free(r);
    return 0;
}

static void win_blit_expose(lane_win *w, const xcb_expose_event_t *ev)
{
    if (!w->d_x.cr || !w->d_img.surface) {
        lane_win_damage_all(w);
        lane_win_draw(w);
        return;
    }
    cairo_save(w->d_x.cr);
    cairo_set_operator(w->d_x.cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_surface(w->d_x.cr, w->d_img.surface, 0, 0);
    cairo_new_path(w->d_x.cr);
    cairo_rectangle(w->d_x.cr, ev->x, ev->y, ev->width, ev->height);
    cairo_clip(w->d_x.cr);
    cairo_paint(w->d_x.cr);
    cairo_restore(w->d_x.cr);
    cairo_surface_flush(w->d_x.surface);
    xcb_flush(w->c);
}

void lane_win_draw(lane_win *w)
{
    if (!w || w->destroyed) return;
    if (w->force_redraw) {
        w->ndamage = 0;
    } else if (w->ndamage == 0) {
        return;
    }

    int full = w->force_redraw;
    cairo_t *cr = w->d_img.cr;
    cairo_save(cr);
    if (!full) {
        cairo_new_path(cr);
        for (int i = 0; i < w->ndamage; i++)
            cairo_rectangle(cr, w->damage[i].x, w->damage[i].y,
                            w->damage[i].w, w->damage[i].h);
        cairo_clip(cr);
    }
    if (w->opts.on_draw)
        w->opts.on_draw(w, &w->d_img, w->opts.ud);
    if (w->root)
        lane_widget_render(w->root, &w->d_img);
    if (w->overlay) {
        cairo_save(cr);
        cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
        cairo_set_source_surface(cr, w->overlay, w->overlay_x, w->overlay_y);
        cairo_paint_with_alpha(cr, w->overlay_alpha);
        cairo_restore(cr);
    }
    cairo_restore(cr);
    cairo_surface_flush(w->d_img.surface);

    cairo_save(w->d_x.cr);
    cairo_set_operator(w->d_x.cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_surface(w->d_x.cr, w->d_img.surface, 0, 0);
    if (!full) {
        cairo_new_path(w->d_x.cr);
        for (int i = 0; i < w->ndamage; i++)
            cairo_rectangle(w->d_x.cr, w->damage[i].x, w->damage[i].y,
                            w->damage[i].w, w->damage[i].h);
        cairo_clip(w->d_x.cr);
    }
    cairo_paint(w->d_x.cr);
    cairo_restore(w->d_x.cr);

    w->ndamage = 0;
    w->force_redraw = 0;
    cairo_surface_flush(w->d_x.surface);
    xcb_flush(w->c);
}

static void win_decode_key(lane_win *w, const xcb_key_press_event_t *ev,
                           int pressed, lane_key *k)
{
    memset(k, 0, sizeof *k);
    k->keycode = ev->detail;
    k->mods = ev->state;
    k->pressed = pressed;
    if (!w->xkb_ctx) {
        w->xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        w->xkb_map = xkb_keymap_new_from_names(w->xkb_ctx, NULL,
                                               XKB_KEYMAP_COMPILE_NO_FLAGS);
        if (w->xkb_map)
            w->xkb_state = xkb_state_new(w->xkb_map);
    }
    if (!w->xkb_state) return;
    xkb_state_update_mask(w->xkb_state, ev->state, 0, 0, 0, 0, 0);
    xkb_keysym_t sym = xkb_state_key_get_one_sym(w->xkb_state, ev->detail);
    k->keysym = (uint32_t)sym;
    if (sym != XKB_KEY_NoSymbol)
        xkb_keysym_get_name(sym, k->name, sizeof k->name);
    xkb_state_key_get_utf8(w->xkb_state, ev->detail, k->text,
                           sizeof k->text);
}

static lane_widget *win_hit(const lane_win *w, double x, double y)
{
    if (!w->root) return NULL;
    return lane_widget_hit(w->root, x, y);
}

static void win_set_hover(lane_win *w, lane_widget *el)
{
    if (w->hover == el) return;
    if (w->hover) lane_widget_set_hover(w->hover, 0);
    w->hover = el;
    if (el) lane_widget_set_hover(el, 1);
}

static void win_set_active(lane_win *w, lane_widget *el)
{
    if (w->active == el) return;
    if (w->active && w->active != el) lane_widget_set_pressed(w->active, 0);
    w->active = el;
    if (el) lane_widget_set_pressed(el, 1);
}

void lane_win_relayout(lane_win *w)
{
    if (!w || !w->root) return;
    lane_widget_ask_min_max(w->root, 0, 0, 0, 0,
                            NULL, NULL, NULL, NULL);
    lane_widget_layout(w->root, 0, 0, w->w, w->h);
}

static void win_resize_surfaces(lane_win *w, int nw, int nh)
{
    lane_draw_finish(&w->d_x);
    lane_draw_finish(&w->d_img);
    xcb_visualtype_t *visual = lane_server_visual(w->srv);
    w->w = nw;
    w->h = nh;
    if (!visual) return;
    w->d_x.surface = cairo_xcb_surface_create(w->c, w->id, visual, nw, nh);
    w->d_x.cr = cairo_create(w->d_x.surface);
    w->d_x.w = nw;
    w->d_x.h = nh;
    lane_draw_setup_pango(&w->d_x);
    w->d_img.surface =
        cairo_image_surface_create(CAIRO_FORMAT_RGB24, nw, nh);
    w->d_img.cr = cairo_create(w->d_img.surface);
    w->d_img.w = nw;
    w->d_img.h = nh;
    lane_draw_setup_pango(&w->d_img);
    w->img_surf = w->d_img.surface;
}

void lane_win_dispatch(lane_win *w, int etype, xcb_generic_event_t *ev)
{
    if (!w || w->destroyed) return;

    switch (etype) {
    case XCB_EXPOSE:
        win_blit_expose(w, (xcb_expose_event_t *)ev);
        break;

    case XCB_CONFIGURE_NOTIFY: {
        xcb_configure_notify_event_t *cev =
            (xcb_configure_notify_event_t *)ev;
        if (cev->width < 1 || cev->height < 1) break;
        w->x = cev->x;
        w->y = cev->y;
        if (cev->width != w->w || cev->height != w->h) {
            win_resize_surfaces(w, cev->width, cev->height);
            lane_win_damage_all(w);
            lane_win_relayout(w);
            if (w->opts.on_resize)
                w->opts.on_resize(w, w->w, w->h, w->opts.ud);
            lane_win_draw(w);
        }
        break;
    }

    case XCB_KEY_PRESS:
    case XCB_KEY_RELEASE: {
        xcb_key_press_event_t *kev = (xcb_key_press_event_t *)ev;
        lane_key k;
        win_decode_key(w, kev, etype == XCB_KEY_PRESS, &k);
        int consumed = 0;
        if (w->focus_widget && w->focus_widget->on_key) {
            int handled = w->focus_widget->on_key(
                w->focus_widget, k.keysym, k.text, k.mods, k.pressed,
                w->focus_widget->event_ud);
            if (k.pressed) consumed = handled;
        }
        if (!consumed && w->opts.on_key)
            w->opts.on_key(w, &k, w->opts.ud);
        if (!consumed && !w->disable_q_close && k.pressed &&
            strcmp(k.text, "q") == 0 &&
            !(k.mods & (XCB_MOD_MASK_CONTROL | XCB_MOD_MASK_1 |
                        XCB_MOD_MASK_4))) {
            lane_win_close(w, "tecla q");
        }
        break;
    }

    case XCB_MOTION_NOTIFY: {
        xcb_motion_notify_event_t *mev = (xcb_motion_notify_event_t *)ev;
        double x = mev->event_x, y = mev->event_y;
        if (lane_xdnd_drag_active()) {
            lane_xdnd_on_motion(w, mev->root_x, mev->root_y, mev->time);
            break;
        }
        if (w->active) {
            if (w->active->on_mouse_move)
                w->active->on_mouse_move(w->active, x - w->active->x,
                                         y - w->active->y,
                                         w->active->event_ud);
        } else {
            lane_widget *hit = win_hit(w, x, y);
            win_set_hover(w, hit);
            if (hit && hit->on_mouse_move)
                hit->on_mouse_move(hit, x - hit->x, y - hit->y,
                                   hit->event_ud);
        }
        if (w->opts.on_mouse_move)
            w->opts.on_mouse_move(w, x, y, w->opts.ud);
        break;
    }

    case XCB_BUTTON_PRESS: {
        xcb_button_press_event_t *bev = (xcb_button_press_event_t *)ev;
        double x = bev->event_x, y = bev->event_y;
        if (w->click_interceptor &&
            w->click_interceptor(w, x, y, bev->detail, w->interceptor_ud))
            break;
        lane_widget *hit = win_hit(w, x, y);
        if (hit) {
            if (bev->detail == 4 || bev->detail == 5) {
                if (hit->on_wheel)
                    hit->on_wheel(hit, bev->detail, hit->event_ud);
            } else {
                win_set_hover(w, hit);
                win_set_active(w, hit);
                if (hit->on_mouse_press)
                    hit->on_mouse_press(hit, x - hit->x, y - hit->y,
                                        bev->detail, hit->event_ud);
            }
        }
        if (w->opts.on_mouse && !w->active)
            w->opts.on_mouse(w, x, y, bev->detail, bev->state, w->opts.ud);
        break;
    }

    case XCB_BUTTON_RELEASE: {
        xcb_button_press_event_t *bev = (xcb_button_press_event_t *)ev;
        double x = bev->event_x, y = bev->event_y;
        if (lane_xdnd_drag_active()) {
            lane_xdnd_on_release(w, bev->detail, bev->time);
            break;
        }
        if (w->active) {
            lane_widget *active = w->active;
            if (active->on_mouse_release)
                active->on_mouse_release(active, x - active->x,
                                         y - active->y, bev->detail,
                                         active->event_ud);
            lane_widget *hit = win_hit(w, x, y);
            if (hit == active && active->on_click)
                active->on_click(active, x - active->x, y - active->y,
                                 active->cud);
            win_set_active(w, NULL);
        }
        if (w->opts.on_mouse_release)
            w->opts.on_mouse_release(w, x, y, bev->detail, bev->state,
                                     w->opts.ud);
        break;
    }

    case XCB_LEAVE_NOTIFY:
        win_set_hover(w, NULL);
        break;

    case XCB_CLIENT_MESSAGE: {
        xcb_client_message_event_t *cev = (xcb_client_message_event_t *)ev;
        xcb_atom_t proto = lane_server_atom(w->srv, "WM_PROTOCOLS");
        xcb_atom_t del = lane_server_atom(w->srv, "WM_DELETE_WINDOW");
        xcb_atom_t takef = lane_server_atom(w->srv, "WM_TAKE_FOCUS");
        if (cev->type == proto && cev->data.data32[0] == del) {
            lane_win_close(w, "WM_DELETE_WINDOW");
        } else if (cev->type == proto && cev->data.data32[0] == takef) {
            if (w->focusable) {
                xcb_set_input_focus(w->c, XCB_INPUT_FOCUS_POINTER_ROOT,
                                    w->id, XCB_CURRENT_TIME);
                xcb_flush(w->c);
            }
        } else {
            lane_xdnd_on_client_message(w, ev);
        }
        break;
    }

    case XCB_SELECTION_NOTIFY:
        lane_xdnd_on_selection_notify(w, ev);
        break;

    case XCB_SELECTION_REQUEST:
        lane_xdnd_on_selection_request(w, ev);
        break;

    case XCB_MAP_NOTIFY:
        lane_win_damage_all(w);
        lane_win_draw(w);
        break;

    case XCB_FOCUS_IN:
        if (w->opts.on_focus) w->opts.on_focus(w, 1, w->opts.ud);
        break;

    case XCB_FOCUS_OUT:
        if (w->opts.on_focus) w->opts.on_focus(w, 0, w->opts.ud);
        break;

    case XCB_DESTROY_NOTIFY:
        win_shutdown(w);
        break;

    default:
        break;
    }
}
