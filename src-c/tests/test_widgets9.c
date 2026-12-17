#include "lane/button.h"
#include "lane/cardbutton.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lane/draw.h"

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static int clicks;
static lane_widget *clicked_widget;

static void on_click(lane_widget *w, double x, double y, void *ud)
{
    (void)x; (void)y; (void)ud;
    clicks++;
    clicked_widget = w;
}

int main(void)
{
    lane_draw d;
    lane_draw_init_image(&d, 300, 200);

    lane_button *b = lane_button_new("Guardar", NULL, on_click, NULL);
    CHECK(b != NULL);
    lane_button_measure(b, &d);
    CHECK(b->base->min_w > 0);
    CHECK(b->base->min_h > 0);
    CHECK(b->base->max_w == b->base->min_w);
    CHECK(b->base->max_h == b->base->min_h);
    CHECK(lane_button_press(b, 5, 5, 3) == 0);
    CHECK(clicks == 0);
    CHECK(lane_button_press(b, 5, 5, 1) == 1);
    CHECK(clicks == 1);
    CHECK(clicked_widget == b->base);
    CHECK(lane_button_press(b, -1, 5, 1) == 0);

    lane_button_set_flat(b, 1);
    CHECK(b->flat == 1);
    CHECK(b->has_border == 0);
    lane_button_set_hover(b, 1);
    lane_button_draw(b, &d);
    lane_button_set_pressed(b, 1);
    lane_button_set_hover(b, 0);
    lane_button_draw(b, &d);
    lane_button_set_pressed(b, 0);
    lane_button_set_flat(b, 0);
    lane_button_draw(b, &d);

    lane_button_set_text(b, "Cancel");
    lane_button_measure(b, &d);
    CHECK(b->base->min_w > 0);
    lane_button_set_colors(b,
                           lane_color_rgba(0.1, 0.1, 0.1, 1),
                           lane_color_rgba(0.2, 0.2, 0.2, 1),
                           lane_color_rgba(0.05, 0.05, 0.05, 1),
                           lane_color_rgba(0.4, 0.4, 0.4, 1),
                           lane_color_rgba(1, 1, 1, 1));
    lane_button_set_padding(b, 10, 4);
    lane_button_set_corner_radius(b, 2);
    lane_button_draw(b, &d);
    cairo_surface_flush(d.surface);
    lane_button_free(b);

    lane_cardbutton *cb = lane_cardbutton_new("Captura", "Pantalla completa",
                                              NULL, on_click, NULL);
    CHECK(cb != NULL);
    CHECK(cb->base->w == 200 && cb->base->h == 110);
    CHECK(cb->base->min_w == 200);
    CHECK(lane_cardbutton_press(cb, 5, 5, 1) == 1);
    CHECK(clicks == 2);
    lane_cardbutton_set_selected(cb, 1);
    lane_cardbutton_set_hover_t(cb, 0.5);
    lane_cardbutton_draw(cb, &d);
    lane_cardbutton_set_hover_t(cb, 2.0);
    CHECK(cb->hover_t == 1.0);
    lane_cardbutton_set_size(cb, 220, 130);
    CHECK(cb->base->w == 220 && cb->base->min_w == 220);
    lane_cardbutton_set_colors(cb,
                               lane_color_rgba(0, 0, 0, 1),
                               lane_color_rgba(0.1, 0.1, 0.1, 1),
                               lane_color_rgba(1, 1, 1, 1),
                               lane_color_rgba(0.5, 0.5, 0.5, 1),
                               lane_color_rgba(0.3, 0.3, 0.3, 1),
                               lane_color_rgba(0.9, 0.7, 0.3, 1));
    lane_cardbutton_draw(cb, &d);
    cairo_surface_flush(d.surface);
    lane_cardbutton_free(cb);

    lane_cardbutton *cb2 = lane_cardbutton_new("Modo", "", "screen-full",
                                               on_click, NULL);
    CHECK(cb2 != NULL);
    lane_cardbutton_draw(cb2, &d);
    lane_cardbutton_free(cb2);

    lane_draw_finish(&d);
    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
