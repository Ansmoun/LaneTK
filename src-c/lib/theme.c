#include "lane/theme.h"
#include "lane/log.h"

#include <ctype.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

static lane_palette *g_theme;
static char g_search_dir[512];

typedef struct {
    lane_theme_watch_fn fn;
    void *ud;
} theme_watch;

static theme_watch g_watchers[16];
static int g_nwatchers;

const char *lane_theme_search_dir(void)
{
    if (g_search_dir[0]) return g_search_dir;
    const char *env = getenv("THEME_PALETTES_DIR");
    return env && *env ? env : "palettes";
}

int lane_theme_set_search_dir(const char *dir)
{
    if (!dir || !*dir) return -1;
    snprintf(g_search_dir, sizeof g_search_dir, "%s", dir);
    return 0;
}

lane_palette *lane_palette_parse(const char *text)
{
    if (!text) return NULL;
    lane_palette *p = calloc(1, sizeof *p);
    if (!p) return NULL;

    const char *line = text;
    while (line && *line) {
        const char *eol = strchr(line, '\n');
        size_t llen = eol ? (size_t)(eol - line) : strlen(line);
        char buf[256];
        if (llen < sizeof buf) {
            memcpy(buf, line, llen);
            buf[llen] = '\0';

            char *eq = strchr(buf, '=');
            char *quote1 = eq ? strchr(eq, '"') : NULL;
            char *quote2 = quote1 ? strchr(quote1 + 1, '"') : NULL;
            if (eq && quote1 && quote2) {
                char *keyend = eq;
                while (keyend > buf &&
                       (keyend[-1] == ' ' || keyend[-1] == '\t'))
                    keyend--;
                char *keystart = keyend;
                while (keystart > buf &&
                       (isalnum((unsigned char)keystart[-1]) ||
                        keystart[-1] == '_'))
                    keystart--;
                size_t klen = (size_t)(keyend - keystart);
                size_t vlen = (size_t)(quote2 - quote1 - 1);
                if (klen > 0 && klen < sizeof p->keys[0] &&
                    vlen < sizeof p->vals[0] &&
                    p->nkeys < LANE_THEME_NKEYS) {
                    memcpy(p->keys[p->nkeys], keystart, klen);
                    p->keys[p->nkeys][klen] = '\0';
                    memcpy(p->vals[p->nkeys], quote1 + 1, vlen);
                    p->vals[p->nkeys][vlen] = '\0';
                    p->nkeys++;
                }
            }
        }
        line = eol ? eol + 1 : NULL;
    }
    return p;
}

lane_palette *lane_palette_load(const char *path)
{
    if (!path || !*path) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char buf[8192];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = '\0';
    lane_palette *p = lane_palette_parse(buf);
    if (p) {
        const char *base = strrchr(path, '/');
        snprintf(p->name, sizeof p->name, "%s",
                 base ? base + 1 : path);
        char *dot = strrchr(p->name, '.');
        if (dot) *dot = '\0';
    }
    return p;
}

void lane_palette_free(lane_palette *p) { free(p); }

const char *lane_palette_get(const lane_palette *p, const char *key)
{
    if (!p || !key) return NULL;
    for (int i = 0; i < p->nkeys; i++)
        if (!strcmp(p->keys[i], key)) return p->vals[i];
    return NULL;
}

lane_color lane_palette_color(const lane_palette *p, const char *key,
                              lane_color fallback)
{
    const char *hex = lane_palette_get(p, key);
    lane_color c;
    if (hex && lane_color_parse(&c, hex) == 0) return c;
    return fallback;
}

const char *lane_palette_name(const lane_palette *p)
{
    return p ? p->name : "";
}

static const char *lane_theme_pick_path(char *out, size_t cap,
                                        const char *path_or_name)
{
    if (!path_or_name || !*path_or_name) return NULL;
    if (path_or_name[0] == '/') {
        snprintf(out, cap, "%s", path_or_name);
        return out;
    }
    if (access(path_or_name, R_OK) == 0) {
        snprintf(out, cap, "%s", path_or_name);
        return out;
    }
    const char *env = getenv("LANETK_PALETTE");
    if (env && *env) {
        if (env[0] == '/') { snprintf(out, cap, "%s", env); return out; }
        snprintf(out, cap, "%s/%s.lua", lane_theme_search_dir(), env);
        if (access(out, R_OK) == 0) return out;
    }
    snprintf(out, cap, "%s/%s.lua", lane_theme_search_dir(), path_or_name);
    return out;
}

int lane_theme_load(const char *path_or_name)
{
    char path[1024];
    if (!lane_theme_pick_path(path, sizeof path, path_or_name)) return -1;
    lane_palette *p = lane_palette_load(path);
    if (!p) {
        LANE_LOGW("theme", "no pude cargar paleta %s", path);
        return -1;
    }
    lane_palette_free(g_theme);
    g_theme = p;
    for (int i = 0; i < g_nwatchers; i++)
        g_watchers[i].fn(g_watchers[i].ud);
    return 0;
}

int lane_theme_reload(void)
{
    if (!g_theme) return -1;
    return lane_theme_load(g_theme->name);
}

lane_palette *lane_theme_current(void) { return g_theme; }

void lane_theme_watch(lane_theme_watch_fn cb, void *ud)
{
    if (!cb || g_nwatchers >= 16) return;
    g_watchers[g_nwatchers].fn = cb;
    g_watchers[g_nwatchers].ud = ud;
    g_nwatchers++;
}

void lane_theme_unwatch(lane_theme_watch_fn cb)
{
    for (int i = 0; i < g_nwatchers; i++) {
        if (g_watchers[i].fn == cb) {
            g_watchers[i] = g_watchers[g_nwatchers - 1];
            g_nwatchers--;
            return;
        }
    }
}
