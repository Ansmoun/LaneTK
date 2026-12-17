#include "lane/xkb.h"
#include "lane/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xkbcommon/xkbcommon.h>

struct lane_xkb {
    struct xkb_context *ctx;
    struct xkb_keymap *map;
    struct xkb_state *state;
    char utf8_buf[32];
    char name_buf[32];
};

int lane_xkb_query_layout(char *out, unsigned buflen)
{
    if (!out || buflen == 0) return -1;
    out[0] = '\0';
    FILE *f = popen("setxkbmap -query 2>/dev/null", "r");
    if (!f) return -1;
    char line[256];
    int found = -1;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "layout:", 7) == 0) {
            char *p = line + 7;
            while (*p == ' ' || *p == '\t') p++;
            char *nl = strchr(p, '\n');
            if (nl) *nl = '\0';
            snprintf(out, buflen, "%s", p);
            found = 0;
            break;
        }
    }
    pclose(f);
    return found;
}

lane_xkb *lane_xkb_new(const lane_xkb_names *names)
{
    lane_xkb *x = calloc(1, sizeof *x);
    if (!x) return NULL;
    x->ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!x->ctx) {
        free(x);
        return NULL;
    }

    struct xkb_rule_names rn;
    memset(&rn, 0, sizeof rn);
    char layout_q[64] = { 0 };
    const struct xkb_rule_names *rnp = NULL;

    if (names && (names->rules || names->model || names->layout ||
                  names->variant || names->options)) {
        rn.rules = names->rules;
        rn.model = names->model;
        rn.layout = names->layout;
        rn.variant = names->variant;
        rn.options = names->options;
        rnp = &rn;
    } else {
        /* env XKB_DEFAULT_* los lee xkbcommon solo; si no hay layout
         * en env, consultamos setxkbmap -query para respetar el
         * layout del servidor X (latam, es, fr...). */
        if (!getenv("XKB_DEFAULT_LAYOUT") &&
            lane_xkb_query_layout(layout_q, sizeof layout_q) == 0 &&
            layout_q[0]) {
            rn.layout = layout_q;
            rnp = &rn;
        }
    }

    x->map = xkb_keymap_new_from_names(x->ctx, rnp, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (!x->map) {
        xkb_context_unref(x->ctx);
        free(x);
        return NULL;
    }
    x->state = xkb_state_new(x->map);
    if (!x->state) {
        xkb_keymap_unref(x->map);
        xkb_context_unref(x->ctx);
        free(x);
        return NULL;
    }
    return x;
}

void lane_xkb_free(lane_xkb *x)
{
    if (!x) return;
    if (x->state) xkb_state_unref(x->state);
    if (x->map) xkb_keymap_unref(x->map);
    if (x->ctx) xkb_context_unref(x->ctx);
    free(x);
}

void lane_xkb_update_key(lane_xkb *x, uint32_t keycode, int direction)
{
    if (!x || !x->state) return;
    enum xkb_key_direction dir =
        direction == LANE_KEY_DOWN ? XKB_KEY_DOWN : XKB_KEY_UP;
    xkb_state_update_key(x->state, keycode, dir);
}

const char *lane_xkb_key_utf8(lane_xkb *x, uint32_t keycode)
{
    if (!x || !x->state) return "";
    int n = xkb_state_key_get_utf8(x->state, keycode, x->utf8_buf,
                                   sizeof x->utf8_buf);
    if (n <= 0) x->utf8_buf[0] = '\0';
    return x->utf8_buf;
}

uint32_t lane_xkb_key_sym(lane_xkb *x, uint32_t keycode)
{
    if (!x || !x->state) return 0;
    return (uint32_t)xkb_state_key_get_one_sym(x->state, keycode);
}

const char *lane_xkb_key_name(lane_xkb *x, uint32_t keycode)
{
    if (!x) return "";
    uint32_t sym = lane_xkb_key_sym(x, keycode);
    if (sym == 0) {
        x->name_buf[0] = '\0';
        return x->name_buf;
    }
    int n = xkb_keysym_get_name((xkb_keysym_t)sym, x->name_buf,
                                sizeof x->name_buf);
    if (n <= 0) x->name_buf[0] = '\0';
    return x->name_buf;
}

void lane_xkb_decode_mods(unsigned x11_state, lane_xkb_mods *out)
{
    if (!out) return;
    out->shift = (x11_state & (1u << 0)) != 0;
    out->lock = (x11_state & (1u << 1)) != 0;
    out->ctrl = (x11_state & (1u << 2)) != 0;
    out->alt = (x11_state & (1u << 3)) != 0;
    out->num = (x11_state & (1u << 4)) != 0;
    out->mod3 = (x11_state & (1u << 5)) != 0;
    out->super = (x11_state & (1u << 6)) != 0;
    out->mod5 = (x11_state & (1u << 7)) != 0;
}

uint32_t lane_xkb_from_name(const char *name)
{
    if (!name || !*name) return 0;
    return (uint32_t)xkb_keysym_from_name(name, XKB_KEYSYM_NO_FLAGS);
}
