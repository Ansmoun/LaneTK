#include "lane/icons.h"
#include "lane/log.h"
#include "lane/svg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ICON_CACHE_CAP 256

typedef struct {
    char name[128];
    int size;
    char path[512];
    cairo_surface_t *surf;
} icon_entry;

static char g_theme[64];
static icon_entry g_cache[ICON_CACHE_CAP];
static int g_ncache;

static const char *ICON_CATS[] = {
    "mimetypes", "places", "actions", "categories",
    "devices", "apps", "applications", "emblems",
    "panel", "status", "stock", "filetypes",
    "filesystems", "symbolic", NULL,
};
static const int ICON_SIZES[] = { 16, 22, 24, 32, 48, 64, 96, 128, 256, 0 };

static int file_exists(const char *p)
{
    return access(p, R_OK) == 0;
}

static int read_gtk_icon_theme(const char *path, char *out, size_t cap)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[256];
    int found = 0;
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "gtk-icon-theme-name", 19)) {
            char *eq = strchr(line, '=');
            if (!eq) continue;
            eq++;
            while (*eq == ' ' || *eq == '\t') eq++;
            char *end = eq + strlen(eq);
            while (end > eq && (end[-1] == '\n' || end[-1] == '"' ||
                                end[-1] == ' '))
                end--;
            *end = '\0';
            if (*eq == '"') eq++;
            snprintf(out, cap, "%s", eq);
            found = 1;
            break;
        }
    }
    fclose(f);
    return found;
}

static void detect_theme(void)
{
    if (g_theme[0]) return;
    const char *home = getenv("HOME") ?: "";
    char path[512];
    const char *cands[] = {
        "/.config/gtk-3.0/settings.ini",
        "/.config/gtk-4.0/settings.ini",
        "/.gtkrc-2.0", NULL,
    };
    for (int i = 0; cands[i]; i++) {
        snprintf(path, sizeof path, "%s%s", home, cands[i]);
        if (read_gtk_icon_theme(path, g_theme, sizeof g_theme)) return;
    }
    snprintf(g_theme, sizeof g_theme, "hicolor");
}

static int collect_parents(char out[][64], int max)
{
    detect_theme();
    int n = 0;
    snprintf(out[n], 64, "%s", g_theme);
    n++;
    for (int i = 0; i < n && n < max; i++) {
        const char *home = getenv("HOME") ?: "";
        char idx[512];
        const char *bases[] = { "/.local/share/icons/", "/usr/share/icons/",
                                NULL };
        for (int b = 0; bases[b]; b++) {
            snprintf(idx, sizeof idx, "%s%s%s/index.theme", home, bases[b],
                     out[i]);
            FILE *f = fopen(idx, "r");
            if (!f) continue;
            char line[256];
            while (fgets(line, sizeof line, f)) {
                if (!strncmp(line, "Inherits", 8)) {
                    char *eq = strchr(line, '=');
                    if (!eq) continue;
                    eq++;
                    char *tok = strtok(eq, ",\n");
                    while (tok && n < max) {
                        while (*tok == ' ') tok++;
                        if (*tok && strcmp(tok, out[0]) != 0) {
                            int dup = 0;
                            for (int k = 0; k < n; k++)
                                if (!strcmp(out[k], tok)) dup = 1;
                            if (!dup) snprintf(out[n++], 64, "%s", tok);
                        }
                        tok = strtok(NULL, ",\n");
                    }
                    break;
                }
            }
            fclose(f);
            break;
        }
    }
    return n;
}

static int try_file(const char *base_dir, const char *name, char *out,
                    size_t cap)
{
    static const char *exts[] = { "svg", "png", NULL };
    for (int i = 0; exts[i]; i++) {
        snprintf(out, cap, "%s/%s.%s", base_dir, name, exts[i]);
        if (file_exists(out)) return 1;
    }
    return 0;
}

static int find_in_theme(const char *theme, const char *name, int size,
                         char *out, size_t cap)
{
    char size_dirs[16][16];
    int nsd = 0;
    if (size > 0) snprintf(size_dirs[nsd++], 16, "%d", size);
    snprintf(size_dirs[nsd++], 16, "scalable");
    for (int i = 0; ICON_SIZES[i] && nsd < 15; i++)
        snprintf(size_dirs[nsd++], 16, "%d", ICON_SIZES[i]);

    const char *home = getenv("HOME") ?: "";
    const char *bases[] = { "/.local/share/icons/", "/usr/share/icons/", NULL };
    char base[512], sd_path[560], cand[640];

    for (int b = 0; bases[b]; b++) {
        snprintf(base, sizeof base, "%s%s%s", home, bases[b], theme);
        for (int s = 0; s < nsd; s++) {
            snprintf(sd_path, sizeof sd_path, "%s/%s", base, size_dirs[s]);
            if (access(sd_path, R_OK) != 0) continue;
            for (int c = 0; ICON_CATS[c]; c++) {
                snprintf(cand, sizeof cand, "%s/%s", sd_path, ICON_CATS[c]);
                if (try_file(cand, name, out, cap)) return 1;
            }
            if (try_file(sd_path, name, out, cap)) return 1;
        }
    }
    out[0] = '\0';
    return 0;
}

const char *lane_icons_theme(void)
{
    detect_theme();
    return g_theme;
}

int lane_icons_set_theme(const char *theme_name)
{
    if (!theme_name || !*theme_name) return -1;
    snprintf(g_theme, sizeof g_theme, "%s", theme_name);
    lane_icons_clear_cache();
    return 0;
}

const char *lane_icons_find_path(const char *name, int size)
{
    if (!name || !*name) return NULL;
    if (size <= 0) size = 22;

    for (int i = 0; i < g_ncache; i++) {
        if (g_cache[i].size == size && !strcmp(g_cache[i].name, name))
            return g_cache[i].path[0] ? g_cache[i].path : NULL;
    }

    char parents[8][64];
    int np = collect_parents(parents, 8);
    char path[512] = "";
    for (int i = 0; i < np; i++) {
        if (find_in_theme(parents[i], name, size, path, sizeof path)) break;
    }

    int slot = -1;
    if (path[0] == '\0') return NULL;
    if (g_ncache < ICON_CACHE_CAP) {
        slot = g_ncache++;
    } else {
        int victim = 0;
        for (int i = 0; i < g_ncache; i++)
            if (!g_cache[i].surf) { victim = i; break; }
        slot = victim;
        if (g_cache[slot].surf) {
            cairo_surface_destroy(g_cache[slot].surf);
            g_cache[slot].surf = NULL;
        }
    }
    icon_entry *e = &g_cache[slot];
    snprintf(e->name, sizeof e->name, "%s", name);
    e->size = size;
    snprintf(e->path, sizeof e->path, "%s", path);
    return path[0] ? e->path : NULL;
}

cairo_surface_t *lane_icons_resolve(const char *name, int size)
{
    if (!name || !*name) return NULL;
    if (size <= 0) size = 22;

    for (int i = 0; i < g_ncache; i++) {
        if (g_cache[i].size == size && !strcmp(g_cache[i].name, name) &&
            g_cache[i].surf)
            return g_cache[i].surf;
    }

    const char *path = lane_icons_find_path(name, size);
    if (!path) return NULL;

    cairo_surface_t *s = NULL;
    size_t plen = strlen(path);
    if (plen > 4 && !strcmp(path + plen - 4, ".svg")) {
        s = lane_svg_render_file(path, (double)size, (double)size);
        if (!s) {
            LANE_LOGW("icons", "svg fallo: %s", path);
            return NULL;
        }
    } else {
        s = cairo_image_surface_create_from_png(path);
        if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
            cairo_surface_destroy(s);
            return NULL;
        }
    }

    for (int i = 0; i < g_ncache; i++) {
        if (g_cache[i].size == size && !strcmp(g_cache[i].name, name)) {
            g_cache[i].surf = s;
            return s;
        }
    }
    cairo_surface_destroy(s);
    return NULL;
}

void lane_icons_clear_cache(void)
{
    for (int i = 0; i < g_ncache; i++) {
        if (g_cache[i].surf) {
            cairo_surface_destroy(g_cache[i].surf);
            g_cache[i].surf = NULL;
        }
    }
    g_ncache = 0;
}

int lane_icons_cache_size(void) { return g_ncache; }
