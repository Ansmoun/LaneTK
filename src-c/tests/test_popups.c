#include "lane/popover.h"
#include "lane/prompt.h"
#include "lane/textpopup.h"
#include "lane/tooltip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static int close_calls;
static void on_close_cb(lane_popover *p, void *ud)
{
    (void)p;
    (void)ud;
    close_calls++;
}

static int tp_close_calls;
static void tp_on_close(lane_textpopup *tp, void *ud)
{
    (void)tp;
    (void)ud;
    tp_close_calls++;
}

static int submit_calls;
static char submit_text[128];
static void on_submit(lane_prompt *p, const char *text, void *ud)
{
    (void)p;
    (void)ud;
    submit_calls++;
    snprintf(submit_text, sizeof submit_text, "%s", text);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    /* clamp puro (sin X): con 0 monitores no debe colgarse */
    {
        int x = -50, y = -50;
        lane_tooltip_clamp(200, 100, 4, &x, &y);
        CHECK(x >= 0 && y >= 0);
        x = -10;
        y = -10;
        lane_popover_clamp(300, 200, 0, &x, &y);
        CHECK(x >= 0 && y >= 0);
    }

    lane_server *s = lane_server_open(NULL);
    if (!s) {
        printf("test_popups: sin display X, saltando parte window\n");
        printf("%d/%d checks OK\n", checks - failures, checks);
        return failures ? 1 : 0;
    }
    CHECK(lane_server_window_count(s) == 0);

    /* tooltip */
    {
        lane_tooltip *tt = lane_tooltip_new(s);
        CHECK(tt != NULL);
        lane_tooltip_set_colors(tt, lane_color_rgba(0.1, 0.1, 0.1, 1),
                                lane_color_rgba(1, 1, 1, 1),
                                lane_color_rgba(0.4, 0.4, 0.4, 1));
        lane_tooltip_show(tt, "hola tooltip", 30, 30);
        CHECK(lane_tooltip_visible(tt));
        CHECK(lane_server_window_count(s) == 1);
        lane_tooltip_show(tt, "segundo", 40, 40);
        CHECK(lane_server_window_count(s) == 1);
        lane_tooltip_close(tt);
        CHECK(!lane_tooltip_visible(tt));
        CHECK(lane_server_window_count(s) == 0);
        lane_tooltip_free(tt);
    }

    /* popover */
    {
        close_calls = 0;
        lane_popover_opts po;
        memset(&po, 0, sizeof po);
        po.width = 200;
        po.height = 100;
        po.x = 50;
        po.y = 50;
        po.radius = 8;
        po.has_border = 1;
        po.on_close = on_close_cb;
        lane_popover *p = lane_popover_show(s, &po);
        CHECK(p != NULL);
        CHECK(lane_popover_visible(p));
        CHECK(lane_server_window_count(s) == 1);

        /* anclado arriba de un rect */
        lane_popover_close(p);
        lane_popover_free(p);
        CHECK(close_calls == 1);
        CHECK(lane_server_window_count(s) == 0);

        lane_popover_opts pa;
        memset(&pa, 0, sizeof pa);
        pa.has_anchor = 1;
        pa.anchor_x = 400;
        pa.anchor_y = 300;
        pa.anchor_w = 60;
        pa.anchor_h = 30;
        pa.side = "below";
        pa.width = 120;
        pa.height = 80;
        pa.on_close = on_close_cb;
        lane_popover *p2 = lane_popover_show(s, &pa);
        CHECK(p2 != NULL);
        int wx = 0, wy = 0;
        lane_win_geometry(lane_popover_window(p2), &wx, &wy, NULL, NULL);
        CHECK(wy == 300 + 30 + 3);
        CHECK(wx == 400 + (60 - 120) / 2);
        lane_popover_close(p2);
        lane_popover_free(p2);
        CHECK(close_calls == 2);
    }

    /* prompt */
    {
        lane_prompt *pr = lane_prompt_new(s, NULL);
        CHECK(pr != NULL);
        lane_prompt_opts po;
        memset(&po, 0, sizeof po);
        po.title = "Contrase\xc3\xb1" "a";
        po.mask = 1;
        po.on_submit = on_submit;
        lane_prompt_show(pr, &po);
        CHECK(lane_prompt_visible(pr));
        CHECK(lane_server_window_count(s) == 1);
        CHECK(!strcmp(lane_prompt_text(pr), ""));
        lane_prompt_close(pr);
        CHECK(!lane_prompt_visible(pr));
        CHECK(lane_server_window_count(s) == 0);
        CHECK(submit_calls == 0);
        lane_prompt_free(pr);
    }

    /* textpopup con body + meta */
    {
        tp_close_calls = 0;
        lane_textpopup_opts to;
        memset(&to, 0, sizeof to);
        to.title = "AndroidRuntime";
        to.width = 640;
        to.height = 400;
        to.fg = lane_color_rgba(0.9, 0.9, 0.9, 1);
        to.muted = lane_color_rgba(0.55, 0.55, 0.6, 1);
        to.accent = lane_color_rgba(0.9, 0.7, 0.2, 1);
        to.separator = lane_color_rgba(0.3, 0.3, 0.3, 1);
        to.urgent = lane_color_rgba(0.9, 0.3, 0.3, 1);
        static const char *mk[2] = { "Nivel", "PID" };
        static const char *mv[2] = { "E", "12345" };
        to.meta_keys = mk;
        to.meta_vals = mv;
        to.nmeta = 2;
        to.body = "FATAL EXCEPTION: main\n\tat Foo.bar(Foo.java:42)\n"
                  "beginning of crash";
        to.on_close = tp_on_close;
        lane_textpopup *tp = lane_textpopup_show(s, &to);
        CHECK(tp != NULL);
        CHECK(lane_textpopup_visible(tp));
        CHECK(lane_server_window_count(s) == 1);

        /* el interceptor se instala en el popup solamente (unico win) */
        lane_textpopup_close(tp);
        /* close libera el handle: no tocar tp despues */
        tp = NULL;
        CHECK(tp_close_calls == 1);
        CHECK(lane_server_window_count(s) == 0);
    }

    /* textpopup con interceptor en ventana hermana */
    {
        lane_win_opts wo;
        memset(&wo, 0, sizeof wo);
        wo.kind = LANE_WIN_NORMAL;
        wo.x = 10;
        wo.y = 10;
        wo.w = 200;
        wo.h = 150;
        wo.title = "hermana";
        lane_win *sister = lane_win_new(s, &wo);
        CHECK(sister != NULL);
        CHECK(lane_server_window_count(s) == 1);

        lane_textpopup_opts to;
        memset(&to, 0, sizeof to);
        to.width = 300;
        to.height = 200;
        to.fg = lane_color_rgba(0.9, 0.9, 0.9, 1);
        to.muted = lane_color_rgba(0.5, 0.5, 0.5, 1);
        to.accent = lane_color_rgba(0.9, 0.7, 0.2, 1);
        to.separator = lane_color_rgba(0.3, 0.3, 0.3, 1);
        to.urgent = lane_color_rgba(0.9, 0.3, 0.3, 1);
        to.body = "linea uno\nlinea dos";
        lane_textpopup *tp = lane_textpopup_show(s, &to);
        CHECK(tp != NULL);
        CHECK(lane_server_window_count(s) == 2);
        lane_textpopup_close(tp);
        CHECK(lane_server_window_count(s) == 1);
        lane_win_close(sister, "test fin");
        CHECK(lane_server_window_count(s) == 0);
    }

    /* wrap_line con draw de imagen */
    {
        lane_draw d;
        CHECK(lane_draw_init_image(&d, 8, 8) == 0);
        int n = 0;
        char **parts = lane_textpopup_wrap_line(
            &d, "palabra palabra palabra", 50.0, "DejaVu Sans 10", &n);
        CHECK(parts != NULL);
        CHECK(n >= 2);
        if (parts) {
            for (int i = 0; i < n; i++) free(parts[i]);
            free(parts);
        }
        n = 0;
        parts = lane_textpopup_wrap_line(&d, "corta", 500.0, "DejaVu Sans 10",
                                         &n);
        CHECK(n == 1);
        if (parts) {
            for (int i = 0; i < n; i++) free(parts[i]);
            free(parts);
        }
        lane_draw_finish(&d);
    }

    lane_server_free(s);
    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
