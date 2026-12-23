#include "lane/text.h"
#include "lane/icon.h"
#include "lane/avatar.h"
#include "lane/kv.h"
#include "lane/svg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    lane_draw d;
    if (lane_draw_init_image(&d, 300, 200) != 0) {
        printf("FALLA: init image\n");
        return 1;
    }
    lane_color fg = lane_color_rgba(0.9, 0.9, 0.9, 1.0);

    lane_text *t = lane_text_new(NULL, fg, "hola mundo");
    CHECK(t != NULL, "text new");
    CHECK(t->base->draw != NULL && t->base->measure != NULL,
          "text conectado al widget");
    CHECK(t->base->min_w > 0 && t->base->min_h > 0,
          "text mide al crear");
    CHECK(t->base->max_w == 10000 && t->base->max_h == 10000,
          "text flexible max");
    double tw = 0, th = 0;
    lane_text_measure(t, &d, &tw, &th);
    CHECK(tw > 0 && th > 0, "text measure > 0");
    CHECK(t->base->min_w == tw && t->base->min_h == th,
          "base usa medida de texto");
    lane_text_set_text(t, "otro texto mas largo para medir");
    lane_text_measure(t, &d, &tw, &th);
    CHECK(tw > 40, "set_text re-mide");
    CHECK(t->base->min_w == tw && t->base->min_h == th,
          "set_text actualiza base");
    CHECK(lane_text_get_text(t) != NULL &&
          strcmp(lane_text_get_text(t), "otro texto mas largo para medir") == 0,
          "get_text");
    lane_text_set_markup(t, "<b>negrita</b> y <i>italica</i>");
    lane_text_measure(t, &d, &tw, &th);
    CHECK(tw > 0, "markup measure");
    double plain_w = tw, plain_h = th;
    lane_widget_layout(t->base, 0, 0, 200, 30);
    lane_widget_render(t->base, &d);
    lane_text_draw(t, &d, 10, 10, 200, 30);
    lane_text_set_align(t, LANE_ALIGN_CENTER);
    lane_text_set_valign(t, LANE_VALIGN_BOTTOM);
    lane_text_set_wrap(t, 1);
    lane_text_draw(t, &d, 0, 50, 100, 100);
    lane_text_draw(t, &d, 0, 50, 10, 10);
    lane_text_measure(t, &d, &tw, &th);
    CHECK(tw == plain_w && th == plain_h,
          "medida no hereda wrap previo");
    lane_text_free(t);

    lane_color muted = lane_color_rgba(0.65, 0.65, 0.70, 1.0);
    lane_text *h = lane_header_new(NULL, muted, "SECCION");
    CHECK(h != NULL && h->fixed, "header new fixed");
    CHECK(h->base->min_w == h->base->max_w &&
          h->base->min_h == h->base->max_h,
          "header fijo a medida de texto");
    lane_text *h0 = lane_header_new(NULL, lane_color_rgba(0, 0, 0, 0), "x");
    CHECK(h0->color.r == 0.65 && h0->color.g == 0.65,
          "header color muted default");
    lane_text_free(h);
    lane_text_free(h0);

    const char *png = "/tmp/lane_test_px.png";
    {
        cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 16, 12);
        cairo_t *cr = cairo_create(s);
        cairo_set_source_rgb(cr, 1, 0, 0);
        cairo_paint(cr);
        cairo_destroy(cr);
        cairo_surface_write_to_png(s, png);
        cairo_surface_destroy(s);
    }

    lane_icon *ic = lane_icon_new(png, 0, 0);
    CHECK(ic != NULL, "icon new");
    CHECK(ic->native_w == 16 && ic->native_h == 12, "icon native size");
    CHECK(ic->width == 16 && ic->height == 12, "icon default size nativo");
    CHECK(lane_icon_surface(ic) != NULL, "icon surface");
    lane_icon_set_size(ic, 32, 24);
    CHECK(ic->width == 32 && ic->height == 24, "icon set_size");
    lane_icon_set_tint_hex(ic, "#ff8800");
    CHECK(ic->has_tint, "icon tint hex");
    lane_icon_set_tint(ic, NULL);
    CHECK(!ic->has_tint, "icon tint clear");
    lane_icon_set_fit_contain(ic, 1);
    lane_icon_draw(ic, &d, 0, 0, 100, 100);
    lane_icon_set_fit_contain(ic, 0);
    lane_icon_set_halign(ic, LANE_ALIGN_RIGHT);
    lane_icon_set_valign(ic, LANE_VALIGN_BOTTOM);
    lane_icon_draw(ic, &d, 0, 0, 100, 100);
    CHECK(lane_icon_set_path(ic, "/tmp/noexiste-lane.png") != 0, "icon path invalido");
    CHECK(lane_icon_surface(ic) == NULL, "icon surface invalido NULL");
    lane_icon_set_path(ic, png);
    CHECK(lane_icon_surface(ic) != NULL, "icon recarga");
    lane_icon_free(ic);

    lane_icon *ic2 = lane_icon_new("/tmp/noexiste.svg", 16, 16);
    CHECK(ic2 != NULL && ic2->width == 16, "icon svg sin resvg cae a default");
    lane_icon_free(ic2);

    lane_avatar *av = lane_avatar_new(96, "ansmoun", NULL);
    CHECK(av != NULL, "avatar new");
    CHECK(av->initial[0] == 'A', "avatar inicial mayuscula");
    lane_avatar_set_initial(av, NULL);
    CHECK(av->initial[0] == '?', "avatar inicial default ?");
    CHECK(lane_avatar_set_image(av, png) == 0, "avatar imagen");
    lane_avatar_set_image(av, NULL);
    lane_avatar_draw(av, &d, 10, 10);
    lane_avatar_set_image(av, png);
    lane_avatar_draw(av, &d, 10, 10);
    lane_avatar_set_ring_width(av, 4);
    lane_avatar_set_accent(av, lane_color_rgba(1, 0, 0, 1));
    lane_avatar_set_bg(av, lane_color_rgba(0, 0, 1, 1));
    lane_avatar_draw(av, &d, 10, 10);
    lane_avatar_free(av);

    lane_kv *kv = lane_kv_new(90, 16);
    CHECK(kv != NULL, "kv new");
    CHECK(lane_kv_add_row(kv, "cpu", "CPU", "%.1f%%") == 0, "kv add cpu");
    CHECK(lane_kv_add_row(kv, "cpu", "dup", NULL) != 0, "kv id duplicado rechazado");
    CHECK(lane_kv_add_row(kv, "mem", "Memoria", "%d MB") == 0, "kv add mem");
    CHECK(lane_kv_count(kv) == 2, "kv count");
    CHECK(lane_kv_set(kv, "cpu", 42.56) == 0, "kv set");
    CHECK(strcmp(kv->values[0], "42.6%") == 0, "kv formato");
    CHECK(lane_kv_set(kv, "nope", 1) != 0, "kv set id invalido");
    CHECK(lane_kv_set_text(kv, "mem", "n/d") == 0, "kv set_text");
    CHECK(strcmp(kv->values[1], "n/d") == 0, "kv texto aplicado");
    CHECK(lane_kv_set_markup(kv, "mem", "<b>1024 MB</b>") == 0, "kv set_markup");
    lane_kv_draw(kv, &d, 0, 0, 280, 60);
    lane_kv_draw(kv, &d, 0, 0, 80, 60);
    lane_kv_draw(kv, &d, 0, 0, 280, 20);
    lane_kv_free(kv);

    lane_draw_finish(&d);
    printf(fails ? "%d fallos\n" : "TODO OK\n", fails);
    return fails ? 1 : 0;
}
