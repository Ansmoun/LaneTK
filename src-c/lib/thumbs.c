#include "lane/thumbs.h"
#include "lane/fs.h"
#include "lane/log.h"
#include "lane/pngmeta.h"
#include "lane/svg.h"
#include "lane/uri.h"

#include <cairo/cairo.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define SOFTWARE_TAG "lanetk-thumbs"

static void thumbs_root(char *out, size_t outsz)
{
    const char *xdg = getenv("XDG_CACHE_HOME");
    if (xdg && *xdg) {
        snprintf(out, outsz, "%.480s/thumbnails", xdg);
        return;
    }
    const char *home = getenv("HOME");
    snprintf(out, outsz, "%s/.cache/thumbnails",
             (home && *home) ? home : "/tmp");
}

static void bucket_dir(char *out, size_t outsz, const char *bucket)
{
    char root[512];
    thumbs_root(root, sizeof root);
    snprintf(out, outsz, "%.400s/%.32s", root, bucket);
}

int lane_thumbs_bucket_side(const char *bucket)
{
    if (!bucket || !*bucket) bucket = "normal";
    if (strcmp(bucket, "normal") == 0) return LANE_THUMB_NORMAL;
    if (strcmp(bucket, "large") == 0) return LANE_THUMB_LARGE;
    if (strcmp(bucket, "x-large") == 0) return LANE_THUMB_X_LARGE;
    if (strcmp(bucket, "xx-large") == 0) return LANE_THUMB_XX_LARGE;
    return 0;
}

static int has_suffix_ci(const char *s, const char *suf)
{
    size_t sl = strlen(s), fl = strlen(suf);
    if (sl < fl) return 0;
    for (size_t i = 0; i < fl; i++) {
        char a = s[sl - fl + i], b = suf[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (a != b) return 0;
    }
    return 1;
}

static int mkdir_p(const char *path)
{
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s", path);
    size_t n = strlen(tmp);
    for (size_t i = 1; i < n; i++) {
        if (tmp[i] == '/') {
            tmp[i] = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
            tmp[i] = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
    return 0;
}

static char *cache_path_for(const char *src, const char *bucket,
                            char *uri_out, size_t uri_sz)
{
    char *uri = lane_uri_file_uri(src);
    if (!uri) return NULL;
    char hex[33];
    lane_uri_md5_str(uri, hex);
    char dir[512];
    bucket_dir(dir, sizeof dir, bucket ? bucket : "normal");
    char *out = malloc(640);
    if (!out) {
        free(uri);
        return NULL;
    }
    snprintf(out, 640, "%.500s/%s.png", dir, hex);
    if (uri_out) snprintf(uri_out, uri_sz, "%s", uri);
    free(uri);
    return out;
}

static cairo_surface_t *decode_scaled(const char *src, int side)
{
    cairo_surface_t *src_surf = NULL;
    if (has_suffix_ci(src, ".svg") || has_suffix_ci(src, ".svgz")) {
        src_surf = lane_svg_render_file(src, (double)side, (double)side);
    } else if (has_suffix_ci(src, ".png")) {
        src_surf = cairo_image_surface_create_from_png(src);
        if (src_surf &&
            cairo_surface_status(src_surf) != CAIRO_STATUS_SUCCESS) {
            cairo_surface_destroy(src_surf);
            src_surf = NULL;
        }
    }
    if (!src_surf) return NULL;

    double sw = (double)cairo_image_surface_get_width(src_surf);
    double sh = (double)cairo_image_surface_get_height(src_surf);
    if (sw < 1 || sh < 1) {
        cairo_surface_destroy(src_surf);
        return NULL;
    }
    double scale = side / (sw > sh ? sw : sh);
    if (scale > 1.0) scale = 1.0;
    int dw = (int)(sw * scale + 0.5);
    int dh = (int)(sh * scale + 0.5);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw == (int)sw && dh == (int)sh) return src_surf;

    cairo_surface_t *dst = cairo_image_surface_create(
        CAIRO_FORMAT_ARGB32, dw, dh);
    cairo_t *cr = cairo_create(dst);
    cairo_scale(cr, scale, scale);
    cairo_set_source_surface(cr, src_surf, 0, 0);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(src_surf);
    if (cairo_surface_status(dst) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(dst);
        return NULL;
    }
    return dst;
}

static int generate(const char *src, const char *bucket, int side,
                    const char *cache_path, const char *file_uri,
                    long long src_mtime, char *err, size_t errsz)
{
    char dir[512];
    bucket_dir(dir, sizeof dir, bucket);
    if (mkdir_p(dir) != 0) {
        snprintf(err, errsz, "mkdir fallo: %s", dir);
        return -1;
    }

    cairo_surface_t *surf = decode_scaled(src, side);
    if (!surf) {
        char marker[640];
        snprintf(marker, sizeof marker, "%.560s.fail", cache_path);
        FILE *mf = fopen(marker, "w");
        if (mf) fclose(mf);
        snprintf(err, errsz, "decode fallo (PNG/SVG no legible)");
        return -1;
    }
    cairo_status_t st = cairo_surface_write_to_png(surf, cache_path);
    cairo_surface_destroy(surf);
    if (st != CAIRO_STATUS_SUCCESS) {
        snprintf(err, errsz, "cairo_surface_write_to_png fallo");
        return -1;
    }

    char mtime_str[32];
    snprintf(mtime_str, sizeof mtime_str, "%lld", src_mtime);
    lane_png_text meta[3] = {
        { "Thumb::URI", NULL },
        { "Thumb::MTime", NULL },
        { "Software", NULL },
    };
    meta[0].value = (char *)file_uri;
    meta[1].value = mtime_str;
    meta[2].value = (char *)SOFTWARE_TAG;
    if (lane_png_meta_write(cache_path, meta, 3) != 0) {
        unlink(cache_path);
        snprintf(err, errsz, "no se pudo escribir metadata");
        return -1;
    }
    return 0;
}

static int cache_is_valid(const char *cache_path, const char *file_uri,
                          long long src_mtime)
{
    lane_fs_stat_t st;
    if (lane_fs_stat(cache_path, &st) != 0 || !st.is_file) return 0;
    lane_png_meta *m = lane_png_meta_read(cache_path);
    if (!m) return 0;
    const char *uri = lane_png_meta_get(m, "Thumb::URI");
    const char *mt = lane_png_meta_get(m, "Thumb::MTime");
    int ok = uri && strcmp(uri, file_uri) == 0 && mt &&
             strtoll(mt, NULL, 10) == src_mtime;
    lane_png_meta_free(m);
    return ok;
}

char *lane_thumbs_ensure(const char *src, const char *bucket, char *err,
                         size_t errsz)
{
    if (err && errsz) err[0] = '\0';
    if (!bucket || !*bucket) bucket = "normal";
    int side = lane_thumbs_bucket_side(bucket);
    if (side == 0) {
        snprintf(err, errsz, "bucket desconocido: %.40s", bucket);
        return NULL;
    }
    char uri[768];
    char *cache_path = cache_path_for(src, bucket, uri, sizeof uri);
    if (!cache_path) {
        snprintf(err, errsz, "no se pudo hashear el URI (path relativo?)");
        return NULL;
    }
    if (err && errsz) err[0] = '\0';

    char fail_marker[640];
    snprintf(fail_marker, sizeof fail_marker, "%.600s.fail", cache_path);
    if (lane_fs_exists(fail_marker)) {
        snprintf(err, errsz, "marcado como fallo previo");
        free(cache_path);
        return NULL;
    }
    long long src_mtime = lane_fs_mtime(src);
    if (src_mtime < 0) {
        snprintf(err, errsz, "origen no existe o sin mtime: %.200s", src);
        free(cache_path);
        return NULL;
    }
    if (cache_is_valid(cache_path, uri, src_mtime)) return cache_path;

    unlink(cache_path);
    if (generate(src, bucket, side, cache_path, uri, src_mtime, err,
                 errsz) != 0) {
        free(cache_path);
        return NULL;
    }
    return cache_path;
}

cairo_surface_t *lane_thumbs_surface(const char *src, const char *bucket,
                                     char *err, size_t errsz)
{
    char *cache_path = lane_thumbs_ensure(src, bucket, err, errsz);
    if (!cache_path) return NULL;
    cairo_surface_t *surf = cairo_image_surface_create_from_png(cache_path);
    if (!surf || cairo_surface_status(surf) != CAIRO_STATUS_SUCCESS) {
        if (surf) cairo_surface_destroy(surf);
        unlink(cache_path);
        free(cache_path);
        snprintf(err, errsz, "cache corrupto, regenerar");
        return NULL;
    }
    free(cache_path);
    return surf;
}

char *lane_thumbs_cache_path(const char *src, const char *bucket)
{
    if (!bucket || !*bucket) bucket = "normal";
    if (lane_thumbs_bucket_side(bucket) == 0) return NULL;
    return cache_path_for(src, bucket, NULL, 0);
}

static int rm_rf(const char *path)
{
    lane_fs_stat_t st;
    if (lane_fs_stat(path, &st) != 0) return 0;
    if (!st.is_dir) return unlink(path);
    DIR *d = opendir(path);
    if (!d) return -1;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;
        char child[600];
        snprintf(child, sizeof child, "%.500s/%.60s", path, de->d_name);
        rm_rf(child);
    }
    closedir(d);
    return rmdir(path);
}

int lane_thumbs_clear(void)
{
    char root[512];
    thumbs_root(root, sizeof root);
    int rc = rm_rf(root);
    if (rc != 0) LANE_LOGW("thumbs", "clear fallo en %s", root);
    return rc;
}
