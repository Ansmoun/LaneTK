#include "lane/icons.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lane/svg.h"
#include <sys/stat.h>
#include <unistd.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static void mkdirs(const char *p)
{
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s", p);
    for (char *c = tmp + 1; *c; c++) {
        if (*c == '/') {
            *c = '\0';
            mkdir(tmp, 0755);
            *c = '/';
        }
    }
    mkdir(tmp, 0755);
}

int main(void)
{
    const char *root = "/tmp/lanetk_icons_test";
    char path[512];
    snprintf(path, sizeof path, "%s/.local/share/icons/TestTheme/scalable/apps", root);
    mkdirs(path);
    snprintf(path, sizeof path, "%s/.local/share/icons/TestTheme/index.theme", root);
    FILE *f = fopen(path, "w");
    if (f) {
        fputs("[Icon Theme]\nName=TestTheme\nInherits=hicolor\n", f);
        fclose(f);
    }
    snprintf(path, sizeof path, "%s/.local/share/icons/TestTheme/scalable/apps/fm.svg", root);
    f = fopen(path, "w");
    if (f) {
        fputs("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" "
              "height=\"16\"><rect width=\"16\" height=\"16\"/></svg>", f);
        fclose(f);
    }

    setenv("HOME", root, 1);
    lane_icons_set_theme("TestTheme");
    CHECK(!strcmp(lane_icons_theme(), "TestTheme"), "set_theme");

    const char *p = lane_icons_find_path("fm", 22);
    CHECK(p != NULL && strstr(p, "fm.svg") != NULL,
          "find_path encuentra svg en cats");

    const char *p2 = lane_icons_find_path("fm", 22);
    CHECK(p2 == p, "cache de path");

    CHECK(lane_icons_find_path("noexiste-xyz", 22) == NULL,
          "icono inexistente -> NULL");

    CHECK(lane_icons_cache_size() >= 1, "cache guarda entradas");
    lane_icons_clear_cache();
    CHECK(lane_icons_cache_size() == 0, "clear_cache");

    if (lane_svg_available()) {
        cairo_surface_t *s = lane_icons_resolve("fm", 16);
        CHECK(s != NULL, "resolve renderiza svg");
        if (s) cairo_surface_destroy(s);
    } else {
        printf("SKIP: resolve (sin resvg)\n");
    }

    char cmd[768];
    snprintf(cmd, sizeof cmd, "rm -rf %s", root);
    if (getenv("KEEP_ICONS") == NULL && system(cmd) != 0)
        printf("aviso: limpieza fallo\n");

    if (fails) { printf("%d fallos\n", fails); return 1; }
    printf("TODO OK\n");
    return 0;
}
