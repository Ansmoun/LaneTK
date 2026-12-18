#include "lane/xsessions.h"
#include "lane/log.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define LANE_XSESSIONS_SYSTEM_DIR "/usr/share/xsessions"

static char *xstrdup(const char *s)
{
    return s ? strdup(s) : NULL;
}

/* Deshace los escapes de la spec .desktop: \n \t \r \\ */
static char *desktop_unescape(const char *v)
{
    size_t n = strlen(v);
    char *out = malloc(n + 1);
    if (!out) return NULL;
    size_t j = 0;
    for (size_t i = 0; i < n; i++) {
        if (v[i] == '\\' && i + 1 < n) {
            char c = v[i + 1];
            if (c == 'n') { out[j++] = '\n'; i++; continue; }
            if (c == 't') { out[j++] = '\t'; i++; continue; }
            if (c == 'r') { out[j++] = '\r'; i++; continue; }
            if (c == '\\') { out[j++] = '\\'; i++; continue; }
        }
        out[j++] = v[i];
    }
    out[j] = '\0';
    return out;
}

/* Quita el sufijo " (algo)" final del Name. */
static void strip_name_suffix(char *name)
{
    size_t n = strlen(name);
    while (n > 0 && (name[n - 1] == ' ' || name[n - 1] == '\t'))
        name[--n] = '\0';
    if (n > 0 && name[n - 1] == ')') {
        for (size_t i = n; i-- > 0;) {
            if (name[i] == '(') {
                size_t pre = i;
                while (pre > 0 && (name[pre - 1] == ' ' ||
                                   name[pre - 1] == '\t'))
                    pre--;
                if (pre > 0) name[pre] = '\0';
                break;
            }
        }
    }
}

static int key_ok(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '-';
}

typedef struct {
    char *name;
    char *exec;
    char *comment;
    char *type;
    char *nodisplay;
    char *hidden;
} desktop_entry;

static void desktop_entry_free(desktop_entry *e)
{
    free(e->name);
    free(e->exec);
    free(e->comment);
    free(e->type);
    free(e->nodisplay);
    free(e->hidden);
    memset(e, 0, sizeof *e);
}

static int is_true(const char *v)
{
    return v && strcasecmp(v, "true") == 0;
}

/* Parsea un .desktop. Devuelve 0 y rellena e si es una sesion
 * valida; -1 si no lo es (e queda liberado). */
static int parse_desktop(const char *path, desktop_entry *e)
{
    memset(e, 0, sizeof *e);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char *line = NULL;
    size_t cap = 0;
    int in_entry = 0;
    ssize_t ln;
    while ((ln = getline(&line, &cap, f)) >= 0) {
        while (ln > 0 && (line[ln - 1] == '\n' || line[ln - 1] == '\r'))
            line[--ln] = '\0';
        if (line[0] == '[') {
            in_entry = strcmp(line, "[Desktop Entry]") == 0;
            continue;
        }
        if (!in_entry) continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *key = line;
        const char *raw = eq + 1;
        size_t klen = strlen(key);
        while (klen > 0 && (key[klen - 1] == ' ' || key[klen - 1] == '\t'))
            klen--;
        if (klen == 0) continue;
        for (size_t i = 0; i < klen; i++) {
            if (!key_ok(key[i])) goto next_line;
        }
        while (*raw == ' ' || *raw == '\t') raw++;
        if (!*raw) continue;
        char *val = desktop_unescape(raw);
        if (!val) continue;
        if (klen == 4 && strncmp(key, "Name", 4) == 0) {
            free(e->name);
            e->name = val;
        } else if (klen == 4 && strncmp(key, "Exec", 4) == 0) {
            free(e->exec);
            e->exec = val;
        } else if (klen == 7 && strncmp(key, "Comment", 7) == 0) {
            free(e->comment);
            e->comment = val;
        } else if (klen == 4 && strncmp(key, "Type", 4) == 0) {
            free(e->type);
            e->type = val;
        } else if (klen == 9 && strncmp(key, "NoDisplay", 9) == 0) {
            free(e->nodisplay);
            e->nodisplay = val;
        } else if (klen == 6 && strncmp(key, "Hidden", 6) == 0) {
            free(e->hidden);
            e->hidden = val;
        } else {
            free(val);
        }
        continue;
next_line:
        continue;
    }
    free(line);
    fclose(f);

    int ok = e->type && strcmp(e->type, "Application") == 0 &&
             !is_true(e->nodisplay) && !is_true(e->hidden) &&
             e->exec && *e->exec && e->name && *e->name;
    if (ok) strip_name_suffix(e->name);
    if (!ok) {
        desktop_entry_free(e);
        return -1;
    }
    return 0;
}

static int session_cmp(const void *a, const void *b)
{
    const lane_xsession *sa = a;
    const lane_xsession *sb = b;
    if (!sa->name || !sb->name) return 0;
    return strcasecmp(sa->name, sb->name);
}

static void add_dir(const char *dir, lane_xsession **items, int *n,
                    int *cap)
{
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        size_t dl = strlen(de->d_name);
        if (dl < 9 || strcmp(de->d_name + dl - 8, ".desktop") != 0) continue;
        char path[512];
        snprintf(path, sizeof path, "%.400s/%.80s", dir, de->d_name);
        desktop_entry e;
        if (parse_desktop(path, &e) != 0) continue;

        char *id = strdup(de->d_name);
        if (id) id[dl - 8] = '\0';

        int dup = 0;
        for (int i = 0; i < *n; i++) {
            if ((*items)[i].id && id && strcmp((*items)[i].id, id) == 0) {
                dup = 1;
                break;
            }
        }
        if (dup) {
            free(id);
            desktop_entry_free(&e);
            continue;
        }
        if (*n >= *cap) {
            int ncap = *cap ? *cap * 2 : 8;
            lane_xsession *ni = realloc(*items,
                                        (size_t)ncap * sizeof **items);
            if (!ni) {
                free(id);
                desktop_entry_free(&e);
                break;
            }
            *items = ni;
            *cap = ncap;
        }
        lane_xsession *s = &(*items)[(*n)++];
        s->id = id;
        s->name = xstrdup(e.name);
        s->exec = xstrdup(e.exec);
        s->comment = xstrdup(e.comment);
        s->path = strdup(path);
        desktop_entry_free(&e);
    }
    closedir(d);
}

lane_xsession_list *lane_xsessions_list(void)
{
    lane_xsession_list *l = calloc(1, sizeof *l);
    if (!l) return NULL;
    int cap = 0;
    const char *home = getenv("HOME");
    if (home && *home) {
        char user_dir[512];
        snprintf(user_dir, sizeof user_dir, "%.400s/.local/share/xsessions",
                 home);
        add_dir(user_dir, &l->items, &l->n, &cap);
    }
    add_dir(LANE_XSESSIONS_SYSTEM_DIR, &l->items, &l->n, &cap);
    if (l->n == 0) {
        free(l->items);
        free(l);
        return NULL;
    }
    qsort(l->items, (size_t)l->n, sizeof *l->items, session_cmp);
    return l;
}

void lane_xsessions_free(lane_xsession_list *l)
{
    if (!l) return;
    for (int i = 0; i < l->n; i++) {
        free(l->items[i].id);
        free(l->items[i].name);
        free(l->items[i].exec);
        free(l->items[i].comment);
        free(l->items[i].path);
    }
    free(l->items);
    free(l);
}

const char *lane_xsessions_build_command(const char *id)
{
    if (!id || !*id) return NULL;
    lane_xsession_list *l = lane_xsessions_list();
    if (!l) return NULL;
    const char *cmd = NULL;
    for (int i = 0; i < l->n; i++) {
        if (l->items[i].id && strcmp(l->items[i].id, id) == 0) {
            cmd = "startx";
            break;
        }
    }
    lane_xsessions_free(l);
    return cmd;
}
