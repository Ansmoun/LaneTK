/* xsettings.c: proveedor XSETTINGS 0.5 (brecha B5). Publica la
 * propiedad _XSETTINGS_SETTINGS en formato del spec: byteorder
 * (1 byte), pad x3, SERIAL CARDINAL32, NSETTINGS CARDINAL32 y
 * entradas {tipo, sin-uso, name-len, name (pad a 4), valor}. */

#include "lane/xsettings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xcb/xproto.h>

#define XSETTINGS_MAX_ENTRIES 64

typedef enum {
    XSET_INT = 0,
    XSET_STRING = 1,
    XSET_COLOR = 2
} xset_type;

typedef struct {
    char name[64];
    xset_type type;
    int i;
    char s[256];
    struct {
        unsigned short r, g, b, a;
    } color;
} xset_entry;

static struct {
    lane_server *srv;
    xcb_window_t win;
    xcb_atom_t sel_atom;
    xcb_atom_t prop_atom;
    xset_entry entries[XSETTINGS_MAX_ENTRIES];
    int nentries;
    unsigned serial;
} xs;

static void publish(void);

int lane_xsettings_init(lane_server *s)
{
    if (!s || xs.win != XCB_NONE) return -1;
    xcb_connection_t *c = lane_server_conn(s);
    if (!c) return -1;

    char selname[32];
    int screen = 0;
    snprintf(selname, sizeof selname, "_XSETTINGS_S%d", screen);
    xcb_intern_atom_cookie_t ck1 =
        xcb_intern_atom(c, 0, strlen(selname), selname);
    xcb_intern_atom_reply_t *r1 = xcb_intern_atom_reply(c, ck1, NULL);
    char propname[] = "_XSETTINGS_SETTINGS";
    xcb_intern_atom_cookie_t ck2 =
        xcb_intern_atom(c, 0, strlen(propname), propname);
    xcb_intern_atom_reply_t *r2 = xcb_intern_atom_reply(c, ck2, NULL);
    if (!r1 || !r2) {
        free(r1);
        free(r2);
        return -1;
    }
    xs.sel_atom = r1->atom;
    xs.prop_atom = r2->atom;
    free(r1);
    free(r2);

    xcb_screen_t *scr = lane_server_screen(s);
    xs.win = xcb_generate_id(c);
    uint32_t mask = XCB_CW_EVENT_MASK;
    uint32_t vals = XCB_EVENT_MASK_PROPERTY_CHANGE;
    xcb_create_window(c, XCB_COPY_FROM_PARENT, xs.win, scr->root, -10, -10,
                      1, 1, 0, XCB_WINDOW_CLASS_INPUT_ONLY,
                      scr->root_visual, mask, &vals);
    xcb_set_selection_owner(c, xs.win, xs.sel_atom, XCB_CURRENT_TIME);

    /* verificar que ganamos la seleccion */
    xcb_get_selection_owner_cookie_t ok =
        xcb_get_selection_owner(c, xs.sel_atom);
    xcb_get_selection_owner_reply_t *orr =
        xcb_get_selection_owner_reply(c, ok, NULL);
    int won = orr && orr->owner == xs.win;
    free(orr);
    if (!won) {
        xcb_destroy_window(c, xs.win);
        xs.win = XCB_NONE;
        return -1;
    }

    xs.srv = s;
    xs.serial = 0;
    xs.nentries = 0;
    publish();
    return 0;
}

void lane_xsettings_free(lane_server *s)
{
    if (!xs.win) return;
    xcb_connection_t *c = lane_server_conn(s ? s : xs.srv);
    if (c) {
        xcb_delete_property(c, xs.win, xs.prop_atom);
        xcb_set_selection_owner(c, XCB_NONE, xs.sel_atom,
                                XCB_CURRENT_TIME);
        xcb_destroy_window(c, xs.win);
        xcb_flush(c);
    }
    xs.win = XCB_NONE;
    xs.nentries = 0;
    xs.srv = NULL;
}

int lane_xsettings_active(void)
{
    return xs.win != XCB_NONE;
}

unsigned lane_xsettings_serial(void)
{
    return xs.serial;
}

static xset_entry *entry(const char *name, xset_type t)
{
    for (int i = 0; i < xs.nentries; i++) {
        if (strcmp(xs.entries[i].name, name) == 0) {
            xs.entries[i].type = t;
            return &xs.entries[i];
        }
    }
    if (xs.nentries >= XSETTINGS_MAX_ENTRIES) return NULL;
    xset_entry *e = &xs.entries[xs.nentries++];
    memset(e, 0, sizeof *e);
    snprintf(e->name, sizeof e->name, "%s", name);
    e->type = t;
    return e;
}

static void publish(void)
{
    if (!xs.win) return;
    xcb_connection_t *c = lane_server_conn(xs.srv);
    if (!c) return;

    /* tamano total */
    size_t total = 12;
    for (int i = 0; i < xs.nentries; i++) {
        xset_entry *e = &xs.entries[i];
        size_t nlen = strlen(e->name);
        size_t npad = (4 - (nlen & 3)) & 3;
        if (e->type == XSET_STRING) {
            size_t vlen = strlen(e->s);
            size_t vpad = (4 - (vlen & 3)) & 3;
            total += 12 + nlen + npad + vlen + vpad;
        } else if (e->type == XSET_INT) {
            total += 12 + nlen + npad + 4;
        } else {
            total += 12 + nlen + npad + 8;
        }
    }

    unsigned char *buf = calloc(1, total);
    if (!buf) return;
    size_t off = 0;
    buf[off++] = 0x6c; /* 'l' LSBFirst */
    off += 3;
    buf[off++] = (unsigned char)(xs.serial & 0xff);
    buf[off++] = (unsigned char)((xs.serial >> 8) & 0xff);
    buf[off++] = (unsigned char)((xs.serial >> 16) & 0xff);
    buf[off++] = (unsigned char)((xs.serial >> 24) & 0xff);
    uint32_t n = (uint32_t)xs.nentries;
    memcpy(buf + off, &n, 4);
    off += 4;

    for (int i = 0; i < xs.nentries; i++) {
        xset_entry *e = &xs.entries[i];
        buf[off++] = (unsigned char)e->type;
        buf[off++] = 0; /* sin-uso */
        uint16_t nlen = (uint16_t)strlen(e->name);
        memcpy(buf + off, &nlen, 2);
        off += 2;
        memcpy(buf + off, e->name, nlen);
        off += nlen;
        off += (4 - (nlen & 3)) & 3;
        if (e->type == XSET_STRING) {
            uint32_t vlen = (uint32_t)strlen(e->s);
            memcpy(buf + off, &vlen, 4);
            off += 4;
            size_t vl = strlen(e->s);
            memcpy(buf + off, e->s, vl);
            off += vl;
            off += (4 - (vl & 3)) & 3;
        } else if (e->type == XSET_INT) {
            int32_t v = e->i;
            memcpy(buf + off, &v, 4);
            off += 4;
        } else {
            uint16_t c4[4];
            c4[0] = e->color.r;
            c4[1] = e->color.g;
            c4[2] = e->color.b;
            c4[3] = e->color.a;
            memcpy(buf + off, c4, 8);
            off += 8;
        }
    }

    xcb_change_property(c, XCB_PROP_MODE_REPLACE, xs.win, xs.prop_atom,
                        xs.prop_atom, 8, (uint32_t)total, buf);
    xcb_flush(c);
    free(buf);
}

int lane_xsettings_set_string(const char *name, const char *value)
{
    if (!name || !value || !xs.win) return -1;
    xset_entry *e = entry(name, XSET_STRING);
    if (!e) return -1;
    snprintf(e->s, sizeof e->s, "%s", value);
    xs.serial++;
    publish();
    return 0;
}

int lane_xsettings_set_int(const char *name, int value)
{
    if (!name || !xs.win) return -1;
    xset_entry *e = entry(name, XSET_INT);
    if (!e) return -1;
    e->i = value;
    xs.serial++;
    publish();
    return 0;
}

int lane_xsettings_set_color(const char *name, int r, int g, int b, int a)
{
    if (!name || !xs.win) return -1;
    xset_entry *e = entry(name, XSET_COLOR);
    if (!e) return -1;
    e->color.r = (unsigned short)(r < 0 ? 0 : r > 0xffff ? 0xffff : r);
    e->color.g = (unsigned short)(g < 0 ? 0 : g > 0xffff ? 0xffff : g);
    e->color.b = (unsigned short)(b < 0 ? 0 : b > 0xffff ? 0xffff : b);
    e->color.a = (unsigned short)(a < 0 ? 0 : a > 0xffff ? 0xffff : a);
    xs.serial++;
    publish();
    return 0;
}
