#include "lane/server.h"
#include "lane/xsettings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xcb/xproto.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

/* Parser XSETTINGS 0.5 independiente (espejo del escritor). */
static int parse_settings(const unsigned char *buf, size_t len,
                          unsigned *serial)
{
    if (len < 8 || buf[0] != 0x6c) return -1;
    *serial = (unsigned)buf[4] | ((unsigned)buf[5] << 8) |
              ((unsigned)buf[6] << 16) | ((unsigned)buf[7] << 24);
    uint32_t n;
    memcpy(&n, buf + 8, 4);
    size_t off = 12;
    for (uint32_t i = 0; i < n && off < len; i++) {
        unsigned char type = buf[off++];
        off++; /* sin-uso */
        uint16_t nlen;
        memcpy(&nlen, buf + off, 2);
        off += 2;
        off += nlen + ((4 - (nlen & 3)) & 3);
        if (type == 0) off += 4;
        else if (type == 1) {
            uint32_t vlen;
            memcpy(&vlen, buf + off, 4);
            off += 4 + vlen + ((4 - (vlen & 3)) & 3);
        } else if (type == 2) off += 8;
        else return -1;
    }
    return off <= len ? 0 : -1;
}

static unsigned read_serial_from_prop(lane_server *s)
{
    xcb_connection_t *c = lane_server_conn(s);
    xcb_intern_atom_cookie_t ck =
        xcb_intern_atom(c, 0, 19, "_XSETTINGS_SETTINGS");
    xcb_intern_atom_reply_t *ar = xcb_intern_atom_reply(c, ck, NULL);
    if (!ar) return 0;
    xcb_atom_t prop = ar->atom;
    free(ar);

    xcb_window_t win = 0;
    xcb_intern_atom_cookie_t ck2 =
        xcb_intern_atom(c, 0, 13, "_XSETTINGS_S0");
    xcb_intern_atom_reply_t *ar2 = xcb_intern_atom_reply(c, ck2, NULL);
    if (!ar2) return 0;
    xcb_atom_t sel = ar2->atom;
    free(ar2);

    xcb_get_selection_owner_cookie_t ok = xcb_get_selection_owner(c, sel);
    xcb_get_selection_owner_reply_t *orr =
        xcb_get_selection_owner_reply(c, ok, NULL);
    if (!orr) return 0;
    win = orr->owner;
    free(orr);
    if (win == XCB_NONE) return 0;

    xcb_get_property_cookie_t pk =
        xcb_get_property(c, 0, win, prop, XCB_ATOM_ANY, 0, 65536);
    xcb_get_property_reply_t *pr = xcb_get_property_reply(c, pk, NULL);
    if (!pr) return 0;
    unsigned serial = 0;
    parse_settings(xcb_get_property_value(pr),
                   (size_t)xcb_get_property_value_length(pr), &serial);
    free(pr);
    return serial;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);

    CHECK(lane_xsettings_init(s) == 0);
    CHECK(lane_xsettings_active());
    CHECK(lane_xsettings_serial() == 0);

    unsigned s0 = read_serial_from_prop(s);
    CHECK(s0 == 0);

    CHECK(lane_xsettings_set_string("Net/ThemeName", "Lane") == 0);
    CHECK(lane_xsettings_set_string("Gtk/FontName",
                                    "DejaVu Sans 10") == 0);
    CHECK(lane_xsettings_set_int("Net/DndThreshold", 4) == 0);
    CHECK(lane_xsettings_set_color("Gtk/CursorTheme", 0xffff, 0x8000, 0,
                                   0xffff) == 0);
    CHECK(lane_xsettings_serial() == 4);

    unsigned s1 = read_serial_from_prop(s);
    CHECK(s1 == 4);

    /* actualizar un valor existente: republish con serial nuevo */
    CHECK(lane_xsettings_set_string("Net/ThemeName", "LaneDark") == 0);
    CHECK(lane_xsettings_serial() == 5);
    unsigned s2 = read_serial_from_prop(s);
    CHECK(s2 == 5);

    /* sin server init no hay sets */
    lane_xsettings_free(s);
    CHECK(!lane_xsettings_active());
    CHECK(lane_xsettings_set_string("x", "y") == -1);

    lane_server_free(s);

    printf("test_xsettings: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
