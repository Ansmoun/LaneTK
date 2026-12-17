#include "lane/screens.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static lane_screen g_cache[8];
static int g_ncache;

int lane_screens_parse(const char *out, lane_screen *list, int max)
{
    if (!out || !list || max <= 0) return 0;
    int n = 0;
    const char *line = out;
    while (line && *line && n < max) {
        const char *eol = strchr(line, '\n');
        size_t llen = eol ? (size_t)(eol - line) : strlen(line);
        char buf[512];
        if (llen < sizeof buf) {
            memcpy(buf, line, llen);
            buf[llen] = '\0';

            char *conn = strstr(buf, " connected");
            if (conn) {
                char name[64] = "";
                int name_n = 0;
                const char *p = buf;
                while (*p && *p != ' ' && name_n < 63) name[name_n++] = *p++;
                name[name_n] = '\0';
                if (name_n > 0) {
                    int primary = strstr(conn, " primary") != NULL;
                    int ww, hh, xx, yy;
                    if (sscanf(conn, "%*[^0-9]%dx%d+%d+%d",
                               &ww, &hh, &xx, &yy) == 4 ||
                        sscanf(strchr(conn, 'd') + 1, " primary %dx%d+%d+%d",
                               &ww, &hh, &xx, &yy) == 4 ||
                        sscanf(conn, " connected %dx%d+%d+%d",
                               &ww, &hh, &xx, &yy) == 4) {
                        snprintf(list[n].name, sizeof list[n].name, "%s", name);
                        list[n].x = xx;
                        list[n].y = yy;
                        list[n].w = ww;
                        list[n].h = hh;
                        list[n].primary = primary;
                        n++;
                    }
                }
            }
        }
        line = eol ? eol + 1 : NULL;
    }
    return n;
}

int lane_screens_list(lane_screen *list, int max)
{
    if (g_ncache > 0) {
        int n = g_ncache < max ? g_ncache : max;
        memcpy(list, g_cache, (size_t)n * sizeof *list);
        return n;
    }
    FILE *f = popen("xrandr --query 2>/dev/null", "r");
    if (!f) return 0;
    char buf[8192];
    size_t got = fread(buf, 1, sizeof buf - 1, f);
    pclose(f);
    buf[got] = '\0';
    int n = lane_screens_parse(buf, list, max);
    if (n > 0 && max >= 8) {
        memcpy(g_cache, list, (size_t)n * sizeof *list);
        g_ncache = n;
    }
    return n;
}

void lane_screens_invalidate(void) { g_ncache = 0; }

int lane_screens_at(const lane_screen *list, int n, int cx, int cy)
{
    for (int i = 0; i < n; i++) {
        if (cx >= list[i].x && cx < list[i].x + list[i].w &&
            cy >= list[i].y && cy < list[i].y + list[i].h)
            return i;
    }
    return n > 0 ? 0 : -1;
}

void lane_screens_center(const lane_screen *s, int *cx, int *cy)
{
    if (!s) return;
    if (cx) *cx = s->x + s->w / 2;
    if (cy) *cy = s->y + s->h / 2;
}

int lane_screens_primary(const lane_screen *list, int n)
{
    for (int i = 0; i < n; i++)
        if (list[i].primary) return i;
    return n > 0 ? 0 : -1;
}
