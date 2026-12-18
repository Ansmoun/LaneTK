#include "lane/util.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

char *lane_util_trim(char *s)
{
    if (!s) return s;
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}

char *lane_util_read_file(const char *path, size_t max)
{
    if (!path) return NULL;
    if (max == 0) max = 4 * 1024 * 1024;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char *buf = malloc(max + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t got = fread(buf, 1, max, f);
    fclose(f);
    buf[got] = '\0';
    return buf;
}

int lane_util_write_file(const char *path, const char *content)
{
    if (!path || !content) return -1;
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    size_t n = fwrite(content, 1, strlen(content), f);
    fclose(f);
    return n == strlen(content) ? 0 : -1;
}

char *lane_util_shell_once(const char *cmd)
{
    if (!cmd) return NULL;
    FILE *f = popen(cmd, "r");
    if (!f) return NULL;
    size_t cap = 4096, got = 0;
    char *out = malloc(cap);
    if (!out) {
        pclose(f);
        return NULL;
    }
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        if (got + n + 1 > cap) {
            cap *= 2;
            char *no = realloc(out, cap);
            if (!no) break;
            out = no;
        }
        memcpy(out + got, buf, n);
        got += n;
    }
    pclose(f);
    out[got] = '\0';
    return out;
}

static int name_matches_ext(const char *name, const char *ext)
{
    const char *dot = strrchr(name, '.');
    if (!dot || dot == name) return 0;
    if (!ext || !*ext) return 1;
    return strcasecmp(dot + 1, ext) == 0;
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

char **lane_util_list_files(const char *dir, const char *ext, int *n_out)
{
    if (n_out) *n_out = 0;
    if (!dir) return NULL;
    DIR *d = opendir(dir);
    if (!d) return NULL;
    char **items = NULL;
    int n = 0, cap = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!name_matches_ext(de->d_name, ext ? ext : "lua")) continue;
        size_t bl = strlen(de->d_name);
        const char *dot = strrchr(de->d_name, '.');
        size_t base = dot ? (size_t)(dot - de->d_name) : bl;
        if (base == 7 && strncmp(de->d_name, "README", 6) == 0) continue;
        if (n >= cap) {
            cap = cap ? cap * 2 : 16;
            char **ni = realloc(items, (size_t)cap * sizeof *ni);
            if (!ni) break;
            items = ni;
        }
        char *name = malloc(base + 1);
        if (!name) break;
        memcpy(name, de->d_name, base);
        name[base] = '\0';
        items[n++] = name;
    }
    closedir(d);
    if (n > 0) qsort(items, (size_t)n, sizeof *items, cmp_str);
    if (n == 0) {
        free(items);
        return NULL;
    }
    if (n_out) *n_out = n;
    return items;
}
