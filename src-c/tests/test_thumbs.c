#include "lane/power.h"
#include "lane/pngmeta.h"
#include "lane/server.h"
#include "lane/svg.h"
#include "lane/thumbs.h"
#include "lane/udev_monitor.h"
#include "lane/uri.h"
#include "lane/window.h"
#include "lane/xshape_anim.h"

#include <cairo/cairo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static void stop_server_cb(lane_server *s, void *ud)
{
    (void)ud;
    lane_server_stop(s);
}

static int xshape_done_calls;
static void xshape_done(void *ud)
{
    (void)ud;
    xshape_done_calls++;
}

static void write_png(const char *path, int w, int h)
{
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w,
                                                    h);
    cairo_t *cr = cairo_create(s);
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.8);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_write_to_png(s, path);
    cairo_surface_destroy(s);
}

static void test_uri(void)
{
    char *u = lane_uri_file_uri("/home/u/foto.png");
    CHECK(u && strcmp(u, "file:///home/u/foto.png") == 0);
    free(u);

    u = lane_uri_file_uri("/home/u/mi foto.png");
    CHECK(u && strcmp(u, "file:///home/u/mi%20foto.png") == 0);
    char *p = lane_uri_to_path(u);
    CHECK(p && strcmp(p, "/home/u/mi foto.png") == 0);
    free(p);
    free(u);

    u = lane_uri_file_uri("/h/ñ.png");
    CHECK(u && strcmp(u, "file:///h/%C3%B1.png") == 0);
    p = lane_uri_to_path(u);
    CHECK(p && strcmp(p, "/h/ñ.png") == 0);
    free(p);
    free(u);

    u = lane_uri_file_uri("/a%20b");
    CHECK(u && strcmp(u, "file:///a%2520b") == 0);
    p = lane_uri_to_path(u);
    CHECK(p && strcmp(p, "/a%20b") == 0);
    free(p);
    free(u);

    u = lane_uri_file_uri("relativo.png");
    CHECK(u == NULL);
    u = lane_uri_file_uri("");
    CHECK(u == NULL);
    u = lane_uri_file_uri(NULL);
    CHECK(u == NULL);

    u = lane_uri_to_path("http://x/y");
    CHECK(u == NULL);
    u = lane_uri_to_path("file://nfs.remote/x");
    CHECK(u == NULL);
    u = lane_uri_to_path("file://localhost/x/y");
    CHECK(u && strcmp(u, "/x/y") == 0);
    free(u);

    char hex[33];
    lane_uri_md5_str("", hex);
    CHECK(strcmp(hex, "d41d8cd98f00b204e9800998ecf8427e") == 0);
    lane_uri_md5_str("abc", hex);
    CHECK(strcmp(hex, "900150983cd24fb0d6963f7d28e17f72") == 0);
}

static void test_pngmeta(void)
{
    const char *png = "/tmp/lane-test-meta.png";
    write_png(png, 8, 8);

    lane_png_meta *m = lane_png_meta_read(png);
    CHECK(m == NULL);
    if (m) lane_png_meta_free(m);
    CHECK(lane_png_meta_read("/tmp") == NULL);
    CHECK(lane_png_meta_read("/no/existe.png") == NULL);

    lane_png_text items[3] = {
        { "Thumb::URI", (char *)"file:///x" },
        { "Thumb::MTime", (char *)"12345" },
        { "Software", (char *)"test" },
    };
    CHECK(lane_png_meta_write(png, items, 3) == 0);
    m = lane_png_meta_read(png);
    CHECK(m != NULL);
    if (m) {
        CHECK(m->n == 3);
        CHECK(strcmp(lane_png_meta_get(m, "Thumb::URI"), "file:///x") == 0);
        CHECK(strcmp(lane_png_meta_get(m, "Thumb::MTime"), "12345") == 0);
        CHECK(strcmp(lane_png_meta_get(m, "Software"), "test") == 0);
        CHECK(lane_png_meta_get(m, "Inexistente") == NULL);
        lane_png_meta_free(m);
    }
    items[1].value = (char *)"999";
    CHECK(lane_png_meta_write(png, items, 3) == 0);
    m = lane_png_meta_read(png);
    CHECK(m != NULL);
    if (m) {
        CHECK(m->n == 3);
        CHECK(strcmp(lane_png_meta_get(m, "Thumb::MTime"), "999") == 0);
        lane_png_meta_free(m);
    }
    CHECK(lane_png_meta_write("/tmp", items, 3) != 0);
}

static void test_thumbs(void)
{
    setenv("XDG_CACHE_HOME", "/tmp/lane-test-cache", 1);
    lane_thumbs_clear();

    const char *src = "/tmp/lane-test-src.png";
    write_png(src, 300, 150);

    char err[128] = { 0 };
    char *cp = lane_thumbs_ensure(src, "normal", err, sizeof err);
    CHECK(cp != NULL);
    if (cp) {
        CHECK(strstr(cp, "/thumbnails/normal/") != NULL);
        CHECK(strstr(cp, ".png") != NULL);
        CHECK(access(cp, R_OK) == 0);
        lane_png_meta *m = lane_png_meta_read(cp);
        CHECK(m != NULL);
        if (m) {
            const char *uri = lane_png_meta_get(m, "Thumb::URI");
            CHECK(uri && strcmp(uri, "file:///tmp/lane-test-src.png") == 0);
            CHECK(lane_png_meta_get(m, "Thumb::MTime") != NULL);
            const char *sw = lane_png_meta_get(m, "Software");
            CHECK(sw && strcmp(sw, "lanetk-thumbs") == 0);
            lane_png_meta_free(m);
        }

        char *cp2 = lane_thumbs_ensure(src, "normal", err, sizeof err);
        CHECK(cp2 && strcmp(cp, cp2) == 0);
        free(cp2);

        cairo_surface_t *surf = lane_thumbs_surface(src, "normal", err,
                                                    sizeof err);
        CHECK(surf != NULL);
        if (surf) {
            CHECK(cairo_image_surface_get_width(surf) == 128);
            CHECK(cairo_image_surface_get_height(surf) == 64);
            cairo_surface_destroy(surf);
        }
    }
    free(cp);

    /* bucket desconocido */
    CHECK(lane_thumbs_ensure(src, "gigante", err, sizeof err) == NULL);
    CHECK(lane_thumbs_bucket_side("x-large") == 512);
    CHECK(lane_thumbs_bucket_side("malo") == 0);

    /* path relativo -> NULL sin crash */
    CHECK(lane_thumbs_ensure("relativo.png", "normal", err, sizeof err) ==
          NULL);
    CHECK(lane_thumbs_cache_path("relativo.png", "normal") == NULL);

    /* formato no soportado -> fail marker */
    FILE *txt = fopen("/tmp/lane-test-bad.jpg", "wb");
    fputs("no es una imagen", txt);
    fclose(txt);
    CHECK(lane_thumbs_ensure("/tmp/lane-test-bad.jpg", "normal", err,
                             sizeof err) == NULL);
    CHECK(lane_thumbs_ensure("/tmp/lane-test-bad.jpg", "normal", err,
                             sizeof err) == NULL);

    /* cache_path sin generar */
    char *pp = lane_thumbs_cache_path(src, "large");
    CHECK(pp && strstr(pp, "/large/"));
    CHECK(access(pp, F_OK) != 0);
    free(pp);

    CHECK(lane_thumbs_clear() == 0);
    CHECK(access("/tmp/lane-test-cache/thumbnails", F_OK) != 0);

    /* SVG: solo si resvg esta disponible en el sandbox */
    if (lane_svg_available()) {
        FILE *f = fopen("/tmp/lane-test-src.svg", "w");
        fputs("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"100\" "
              "height=\"50\"><rect width=\"100\" height=\"50\" "
              "fill=\"red\"/></svg>",
              f);
        fclose(f);
        char *sp = lane_thumbs_ensure("/tmp/lane-test-src.svg", "normal",
                                      err, sizeof err);
        CHECK(sp != NULL);
        free(sp);
    }
    lane_thumbs_clear();
}

static void test_power(void)
{
    setenv("LANE_POWER_CONFIG", "/tmp/lane-test-power.conf", 1);
    unlink("/tmp/lane-test-power.conf");

    lane_power_cfg *cfg = lane_power_load();
    CHECK(cfg != NULL);
    if (cfg) {
        CHECK(cfg->n == 3);
        CHECK(cfg->active && strcmp(cfg->active, "balanceado") == 0);
        const lane_power_mode *m = lane_power_find(cfg, "ahorro");
        CHECK(m && m->min_perf_pct == 30 && m->max_perf_pct == 50 &&
              m->no_turbo == 1);
        CHECK(m->governor && strcmp(m->governor, "powersave") == 0);
        CHECK(lane_power_find(cfg, "inexistente") == NULL);
        CHECK(access("/tmp/lane-test-power.conf", F_OK) == 0);
        lane_power_free(cfg);
    }

    /* roundtrip save/load */
    cfg = lane_power_load();
    CHECK(cfg != NULL);
    if (cfg) {
        free(cfg->active);
        cfg->active = strdup("ahorro");
        CHECK(lane_power_save(cfg) == 0);
        lane_power_free(cfg);
    }
    cfg = lane_power_load();
    CHECK(cfg != NULL);
    if (cfg) {
        CHECK(cfg->active && strcmp(cfg->active, "ahorro") == 0);
        CHECK(cfg->n == 3);

        char out[256];
        CHECK(lane_power_apply(cfg, "inexistente", NULL, out,
                               sizeof out) != 0);
        /* helper no instalado en sandbox: fallo limpio, no crash */
        if (!lane_power_helper_installed()) {
            CHECK(lane_power_apply(cfg, "ahorro", NULL, out,
                                   sizeof out) != 0);
        }
        lane_power_free(cfg);
    }

    /* config corrupto -> defaults */
    FILE *f = fopen("/tmp/lane-test-power.conf", "w");
    fputs("===basura(((", f);
    fclose(f);
    cfg = lane_power_load();
    CHECK(cfg && cfg->n == 3);
    lane_power_free(cfg);

    lane_power_state st;
    lane_power_detect(&st);
    CHECK(st.min_perf_pct >= -1 && st.min_perf_pct <= 100);
    CHECK(st.no_turbo >= -1 && st.no_turbo <= 1);
}

static void test_xshape(lane_server *s)
{
    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_MENU;
    wo.x = 100;
    wo.y = 100;
    wo.w = 200;
    wo.h = 100;
    lane_win *w = lane_win_new(s, &wo);
    CHECK(w != NULL);
    if (!w) return;

    lane_xshape_anim *a = lane_xshape_anim_attach(s, w, 200, 100, 12, 60, 4);
    CHECK(a != NULL);
    if (a) {
        CHECK(lane_xshape_anim_visible(a) == 0);
        lane_xshape_anim_snap(a, 1, xshape_done, NULL);
        CHECK(lane_xshape_anim_visible(a) == 1);
        CHECK(xshape_done_calls == 1);

        lane_xshape_anim_hide(a, xshape_done, NULL);
        lane_server_add_timer(s, 500, 1, stop_server_cb, NULL);
        lane_server_run(s);
        CHECK(lane_xshape_anim_visible(a) == 0);
        CHECK(xshape_done_calls == 2);

        lane_xshape_anim_show(a, xshape_done, NULL);
        lane_xshape_anim_reset(a);
        CHECK(lane_xshape_anim_visible(a) == 0);
        lane_xshape_anim_free(a);
    }
    lane_win_free(w);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    test_uri();
    test_pngmeta();
    test_thumbs();
    test_power();

    /* udev: fail-soft (con o sin libudev, jamas crash) */
    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);
    if (s) {
        lane_udev *u = lane_udev_monitor_new(s, "block", NULL, NULL, NULL);
        CHECK(u == NULL);
        lane_udev_close(u);
    }

    if (s) {
        test_xshape(s);
        lane_server_free(s);
    }

    printf("test_thumbs: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
