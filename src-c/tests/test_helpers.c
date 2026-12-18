#include "lane/async.h"
#include "lane/format.h"
#include "lane/images.h"
#include "lane/json.h"
#include "lane/lru.h"
#include "lane/server.h"
#include "lane/util.h"
#include "lane/window.h"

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

/* ── lru ───────────────────────────────────────────────────────── */

static int evict_count;
static void evict_cb(const char *key, void *value, void *ud)
{
    (void)key;
    (void)value;
    (void)ud;
    evict_count++;
}

static void test_lru(void)
{
    lane_lru *c = lane_lru_new(3, 0, evict_cb, NULL);
    CHECK(c != NULL);
    if (!c) return;

    lane_lru_put(c, "a", (void *)1, 0);
    lane_lru_put(c, "b", (void *)2, 0);
    lane_lru_put(c, "c", (void *)3, 0);
    CHECK(lane_lru_len(c) == 3);

    /* toca a: ahora el LRU es b */
    int found = 0;
    CHECK(lane_lru_get(c, "a", &found) == (void *)1 && found);
    lane_lru_put(c, "d", (void *)4, 0);
    CHECK(lane_lru_len(c) == 3);
    CHECK(lane_lru_get(c, "b", &found) == NULL && !found);
    CHECK(evict_count == 1);
    CHECK(lane_lru_get(c, "a", &found) == (void *)1 && found);

    /* actualizacion in place no crece */
    lane_lru_put(c, "a", (void *)10, 0);
    CHECK(lane_lru_len(c) == 3);
    CHECK(lane_lru_get(c, "a", &found) == (void *)10);

    /* miss negativo: valor NULL presente */
    lane_lru_put(c, "miss", NULL, 0);
    CHECK(lane_lru_get(c, "miss", &found) == NULL && found);

    lane_lru_remove(c, "a");
    CHECK(lane_lru_len(c) == 2);
    lane_lru_stats st;
    lane_lru_get_stats(c, &st);
    CHECK(st.evictions >= 1 && st.hits >= 3 && st.misses >= 1);

    lane_lru_clear(c);
    CHECK(lane_lru_len(c) == 0);
    lane_lru_free(c);

    /* presupuesto en bytes */
    lane_lru *bc = lane_lru_new(100, 100, NULL, NULL);
    lane_lru_put(bc, "big1", (void *)1, 80);
    lane_lru_put(bc, "big2", (void *)2, 80);
    CHECK(lane_lru_len(bc) == 1);
    CHECK(lane_lru_get(bc, "big1", &found) == NULL && !found);
    CHECK(lane_lru_get(bc, "big2", &found) == (void *)2 && found);
    lane_lru_free(bc);
}

/* ── images ────────────────────────────────────────────────────── */

static void write_png(const char *path, int w, int h)
{
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w,
                                                    h);
    cairo_t *cr = cairo_create(s);
    cairo_set_source_rgb(cr, 0.5, 0.5, 0.5);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_write_to_png(s, path);
    cairo_surface_destroy(s);
}

static void test_images(void)
{
    lane_images_configure(8 * 1024 * 1024);
    lane_images_clear();

    const char *png = "/tmp/lane-test-img.png";
    write_png(png, 300, 150);

    int w = 0, h = 0;
    CHECK(lane_images_info(png, &w, &h) == 0 && w == 300 && h == 150);
    CHECK(lane_images_info("/tmp", &w, &h) != 0);
    CHECK(lane_images_info("/tmp/lane-test-img.txt", &w, &h) != 0);

    char err[128] = { 0 };
    cairo_surface_t *s = lane_images_decode(png, err, sizeof err);
    CHECK(s != NULL);
    if (s) {
        CHECK(cairo_image_surface_get_width(s) == 300);
        CHECK(cairo_image_surface_get_height(s) == 150);
        cairo_surface_destroy(s);
    }

    cairo_surface_t *sc = lane_images_decode_scaled(png, 100, 100, err,
                                                    sizeof err);
    CHECK(sc != NULL);
    if (sc) {
        CHECK(cairo_image_surface_get_width(sc) == 100);
        CHECK(cairo_image_surface_get_height(sc) == 50);
        cairo_surface_destroy(sc);
    }

    cairo_surface_t *c1 = lane_images_surface(png, 100, 100, err,
                                              sizeof err);
    CHECK(c1 != NULL);
    cairo_surface_t *c2 = lane_images_surface(png, 100, 100, err,
                                              sizeof err);
    CHECK(c2 == c1);
    long long bytes = 0, evictions = 0;
    int items = 0;
    lane_images_stats(&bytes, &items, &evictions);
    CHECK(items == 1);
    CHECK(bytes == 100LL * 50 * 4);
    lane_images_clear();
    lane_images_stats(&bytes, &items, &evictions);
    CHECK(items == 0);

    FILE *f = fopen("/tmp/lane-test-img.jpg", "wb");
    fputs("no es imagen", f);
    fclose(f);
    CHECK(lane_images_decode("/tmp/lane-test-img.jpg", err, sizeof err) ==
          NULL);
    CHECK(err[0] != '\0');
    CHECK(lane_images_decode("/no/existe.png", err, sizeof err) == NULL);
}

/* ── format ────────────────────────────────────────────────────── */

static void test_format(void)
{
    char buf[128];
    lane_format_mb(0, buf, sizeof buf);
    CHECK(strcmp(buf, "0 MB") == 0);
    lane_format_mb(1024, buf, sizeof buf);
    CHECK(strcmp(buf, "1 MB") == 0);
    lane_format_mb(1536, buf, sizeof buf);
    CHECK(strcmp(buf, "1 MB") == 0);
    lane_format_mb(1572864, buf, sizeof buf);
    CHECK(strcmp(buf, "1.5 GB") == 0);
    lane_format_mb(-5, buf, sizeof buf);
    CHECK(strcmp(buf, "0 MB") == 0);

    lane_format_bytes(512, buf, sizeof buf);
    CHECK(strcmp(buf, "512 B") == 0);
    lane_format_bytes(1536, buf, sizeof buf);
    CHECK(strcmp(buf, "1.5 KB") == 0);
    lane_format_bytes(1048576, buf, sizeof buf);
    CHECK(strcmp(buf, "1.0 MB") == 0);

    lane_format_speed(1536, buf, sizeof buf);
    CHECK(strcmp(buf, "1.5 KB/s") == 0);

    lane_format_uptime(45 * 60, buf, sizeof buf);
    CHECK(strcmp(buf, "45m") == 0);
    lane_format_uptime(3661, buf, sizeof buf);
    CHECK(strcmp(buf, "1h 1m") == 0);
    lane_format_uptime(90061, buf, sizeof buf);
    CHECK(strcmp(buf, "1d 1h 1m") == 0);

    lane_format_date(buf, sizeof buf);
    CHECK(strstr(buf, " de ") != NULL);

    lane_format_greeting(8, buf, sizeof buf);
    CHECK(strcmp(buf, "Buenos dias,") == 0);
    lane_format_greeting(13, buf, sizeof buf);
    CHECK(strcmp(buf, "Buenas tardes,") == 0);
    lane_format_greeting(23, buf, sizeof buf);
    CHECK(strcmp(buf, "Buenas noches,") == 0);
}

/* ── util ──────────────────────────────────────────────────────── */

static void test_util(void)
{
    char s[] = "  hola mundo \t\n";
    CHECK(strcmp(lane_util_trim(s), "hola mundo") == 0);

    CHECK(lane_util_write_file("/tmp/lane-test-util.txt",
                               "contenido de prueba") == 0);
    char *c = lane_util_read_file("/tmp/lane-test-util.txt", 0);
    CHECK(c && strcmp(c, "contenido de prueba") == 0);
    free(c);
    CHECK(lane_util_read_file("/no/existe.txt", 0) == NULL);
    CHECK(lane_util_write_file("/no/existe/x.txt", "x") != 0);

    char *out = lane_util_shell_once("echo hola-shell");
    CHECK(out && strcmp(out, "hola-shell\n") == 0);
    free(out);

    mkdir("/tmp/lane-test-dir", 0755);
    lane_util_write_file("/tmp/lane-test-dir/b.lua", "b");
    lane_util_write_file("/tmp/lane-test-dir/a.lua", "a");
    lane_util_write_file("/tmp/lane-test-dir/c.txt", "c");
    lane_util_write_file("/tmp/lane-test-dir/README", "r");
    int n = 0;
    char **files = lane_util_list_files("/tmp/lane-test-dir", "lua", &n);
    CHECK(files && n == 2);
    if (files) {
        CHECK(strcmp(files[0], "a") == 0 && strcmp(files[1], "b") == 0);
        for (int i = 0; i < n; i++) free(files[i]);
        free(files);
    }
    CHECK(lane_util_list_files("/no/existe", "lua", &n) == NULL);
}

/* ── json ──────────────────────────────────────────────────────── */

static void test_json(void)
{
    const char *src =
        "{\"nombre\":\"jose\\u00f1\",\"edad\":30,\"vivo\":true,"
        "\"nada\":null,\"tags\":[\"a\",\"b\"],"
        "\"anidado\":{\"x\":-1.5,\"esc\":\"l\\nb\\tc\"}}";
    lane_json *j = lane_json_parse(src);
    CHECK(j != NULL);
    if (!j) return;
    CHECK(strcmp(lane_json_str(lane_json_get(j, "nombre")), "joseñ") == 0);
    CHECK(lane_json_num(lane_json_get(j, "edad")) == 30);
    CHECK(lane_json_bool(lane_json_get(j, "vivo")) == 1);
    const lane_json *nada = lane_json_get(j, "nada");
    CHECK(nada && nada->type == LANE_JSON_NULL);
    const lane_json *tags = lane_json_get(j, "tags");
    CHECK(lane_json_len(tags) == 2);
    CHECK(strcmp(lane_json_str(lane_json_at(tags, 0)), "a") == 0);
    const lane_json *anidado = lane_json_get(j, "anidado");
    CHECK(lane_json_num(lane_json_get(anidado, "x")) == -1.5);
    CHECK(strcmp(lane_json_str(lane_json_get(anidado, "esc")),
                 "l\nb\tc") == 0);
    CHECK(lane_json_get(j, "inexistente") == NULL);

    char *enc = lane_json_encode(j);
    CHECK(enc != NULL);
    if (enc) {
        lane_json *j2 = lane_json_parse(enc);
        CHECK(j2 != NULL);
        if (j2) {
            CHECK(strcmp(lane_json_str(lane_json_get(j2, "nombre")),
                         "joseñ") == 0);
            lane_json_free(j2);
        }
        free(enc);
    }
    lane_json_free(j);

    CHECK(lane_json_parse("{roto") == NULL);
    CHECK(lane_json_parse("") == NULL);
    CHECK(lane_json_parse(NULL) == NULL);
    CHECK(lane_json_parse("[1, 2,") == NULL);
    CHECK(lane_json_parse("{\"a\":1} extra") == NULL);

    /* tope de profundidad */
    char deep[512];
    strcpy(deep, "1");
    for (int i = 0; i < 80; i++) strcat(deep, "[");
    CHECK(lane_json_parse(deep) == NULL);

    /* constructores */
    lane_json *o = lane_json_new_obj();
    CHECK(o != NULL);
    if (o) {
        CHECK(lane_json_obj_set(o, "k", lane_json_new_num(7)) == 0);
        lane_json *arr = lane_json_new_arr();
        CHECK(arr && lane_json_arr_push(arr, lane_json_new_str("v")) == 0);
        CHECK(lane_json_obj_set(o, "arr", arr) == 0);
        char *e = lane_json_encode(o);
        CHECK(e && strcmp(e, "{\"k\":7,\"arr\":[\"v\"]}") == 0);
        free(e);
        lane_json_free(o);
    }
}

/* ── async ─────────────────────────────────────────────────────── */

static int async_ok_code = -99;
static char async_out[128];
static lane_server *async_srv;

static void stop_cb(lane_server *s, void *ud)
{
    (void)ud;
    lane_server_stop(s);
}

static void async_done(int code, const char *out, void *ud)
{
    (void)ud;
    async_ok_code = code;
    snprintf(async_out, sizeof async_out, "%s", out ? out : "");
    lane_server_stop(async_srv);
}

static lane_win *open_dummy(lane_server *s)
{
    lane_win_opts wo;
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_MENU;
    wo.w = 10;
    wo.h = 10;
    return lane_win_new(s, &wo);
}

static void test_async(lane_server *s)
{
    /* ventana dummy: exit_on_empty corta el loop sin ventanas; el run
     * cierra las ventanas al terminar, así que cada run necesita la suya */
    CHECK(open_dummy(s) != NULL);

    async_srv = s;
    async_ok_code = -99;
    async_out[0] = '\0';
    lane_async *a = lane_async_run(s, "echo hola-async; echo err >&2",
                                   5000, async_done, NULL);
    CHECK(a != NULL);
    lane_server_add_timer(s, 5000, 1, stop_cb, NULL);
    lane_server_run(s);
    CHECK(async_ok_code == 0);
    CHECK(strstr(async_out, "hola-async") != NULL);
    CHECK(strstr(async_out, "err") != NULL);

    /* timeout */
    async_ok_code = -99;
    async_out[0] = '\0';
    lane_async *b = lane_async_run(s, "sleep 5", 300, async_done, NULL);
    CHECK(b != NULL);
    CHECK(open_dummy(s) != NULL);
    lane_server_add_timer(s, 5000, 1, stop_cb, NULL);
    lane_server_run(s);
    CHECK(async_ok_code == -1);

    /* cmd invalido */
    async_ok_code = -99;
    lane_async *c = lane_async_run(s, NULL, 1000, async_done, NULL);
    CHECK(c == NULL);
    CHECK(async_ok_code == -1);

    /* cancel */
    async_ok_code = -99;
    lane_async *d = lane_async_run(s, "sleep 5", 0, async_done, NULL);
    CHECK(d != NULL);
    lane_async_cancel(d);
    CHECK(async_ok_code == -1);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    test_lru();
    test_images();
    test_format();
    test_util();
    test_json();

    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);
    if (s) {
        test_async(s);
        lane_server_free(s);
    }

    printf("test_helpers: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
