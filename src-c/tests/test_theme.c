#include "lane/screens.h"
#include "lane/theme.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static const char *XRANDR_OUT =
    "Screen 0: minimum 8 x 8, current 1920 x 1080, maximum 32767 x 32767\n"
    "VGA-1 connected primary 1024x768+0+0 (normal left inverted right x axis y axis) 304mm x 228mm\n"
    "LVDS-1 connected 1920x1080+1024+0 (normal left inverted right x axis y axis) 344mm x 194mm\n"
    "HDMI-1 disconnected (normal left inverted right x axis y axis)\n";

static int reloads;
static void on_reload(void *ud) { (void)ud; reloads++; }

int main(void)
{
    lane_screen scr[8];
    int n = lane_screens_parse(XRANDR_OUT, scr, 8);
    CHECK(n == 2, "parse: 2 monitores conectados");
    CHECK(!strcmp(scr[0].name, "VGA-1") && scr[0].w == 1024 &&
          scr[0].h == 768 && scr[0].x == 0 && scr[0].y == 0,
          "parse VGA-1 geom");
    CHECK(scr[0].primary == 1, "VGA-1 primary");
    CHECK(!strcmp(scr[1].name, "LVDS-1") && scr[1].x == 1024 && scr[1].h == 1080,
          "parse LVDS-1 geom");

    CHECK(lane_screens_at(scr, n, 1500, 100) == 1, "at cae en LVDS-1");
    CHECK(lane_screens_at(scr, n, 500, 500) == 0, "at cae en VGA-1");
    CHECK(lane_screens_primary(scr, n) == 0, "primary index");
    int cx, cy;
    lane_screens_center(&scr[0], &cx, &cy);
    CHECK(cx == 512 && cy == 384, "center VGA-1");

    static const char *PAL =
        "return {\n"
        "    meta = { name = \"Test\" },\n"
        "    colors = {\n"
        "        bg        = \"#1d2021\",\n"
        "        fg        = \"#ebdbb2\",\n"
        "        accent    = \"#d79921\",\n"
        "    },\n"
        "    semantic = {\n"
        "        muted     = \"#928374\",\n"
        "    },\n"
        "}\n";
    lane_palette *p = lane_palette_parse(PAL);
    CHECK(p != NULL, "palette parse");
    CHECK(p && lane_palette_get(p, "bg") &&
          !strcmp(lane_palette_get(p, "bg"), "#1d2021"), "get bg");
    CHECK(p && lane_palette_get(p, "muted") &&
          !strcmp(lane_palette_get(p, "muted"), "#928374"), "get semantic");
    CHECK(p && lane_palette_get(p, "nope") == NULL, "get inexistente");
    lane_color c = lane_palette_color(p, "accent",
                                      lane_color_rgba(0, 0, 0, 1));
    CHECK(c.r > 0.8 && c.g > 0.5 && c.b < 0.3, "accent -> color cairo");
    lane_color fb = lane_palette_color(p, "nope", lane_color_rgba(1, 0, 0, 1));
    CHECK(fb.r == 1.0, "fallback en clave faltante");
    lane_palette_free(p);

    const char *path = "/tmp/lanetk_test_palette.lua";
    FILE *f = fopen(path, "w");
    if (f) { fputs(PAL, f); fclose(f); }
    lane_theme_set_search_dir("/tmp");
    reloads = 0;
    lane_theme_watch(on_reload, NULL);
    CHECK(lane_theme_load("lanetk_test_palette") == 0, "theme load por nombre");
    CHECK(lane_theme_current() != NULL, "theme current");
    CHECK(lane_theme_current() && lane_palette_get(lane_theme_current(), "fg") &&
          !strcmp(lane_palette_get(lane_theme_current(), "fg"), "#ebdbb2"),
          "theme current expone claves");
    CHECK(lane_theme_load("gruvbox-warm") == -1, "paleta inexistente falla");
    CHECK(lane_theme_current() != NULL &&
          lane_palette_get(lane_theme_current(), "bg") &&
          !strcmp(lane_palette_get(lane_theme_current(), "bg"), "#1d2021"),
          "current intacto tras fallo");
    CHECK(reloads == 1, "watcher notificado 1 vez");
    lane_theme_unwatch(on_reload);
    unlink(path);

    if (fails) { printf("%d fallos\n", fails); return 1; }
    printf("TODO OK\n");
    return 0;
}
