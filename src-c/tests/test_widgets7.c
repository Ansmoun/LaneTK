#include "lane/paletteui.h"
#include "lane/logoutbutton.h"
#include "lane/actions.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, select_hits, run_ok;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static void cb_pal(const char *name, void *ud)
{
    (void)ud;
    select_hits++;
    select_hits += (int)strlen(name) * 0;
}
static int run_cb(const char *label, const char *cmd, void *ud)
{
    (void)label; (void)cmd; (void)ud;
    return run_ok;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    lane_draw d;
    if (lane_draw_init_image(&d, 400, 300) != 0) {
        printf("FALLA: init image\n");
        return 1;
    }

    lane_palettepreview *pp = lane_palettepreview_new(NULL, 20);
    CHECK(pp != NULL, "palettepreview new");
    CHECK(pp->swatch_h == 20 && pp->nkeys == 5, "palettepreview defaults");
    lane_palettepreview_draw(pp, &d, 0, 0, 200, 30);
    CHECK(lane_color_parse(&(lane_color){0}, "#000000") == 0, "color parse ok");
    lane_palettepreview_set_palette(pp, "/tmp/lane_pal_test.lua");
    FILE *f = fopen("/tmp/lane_pal_test.lua", "w");
    CHECK(f != NULL, "paleta test crear");
    if (f) {
        fputs("return { colors = { bg = \"#101010\", bg_card = \"#202020\","
              " accent = \"#4040ff\", fg = \"#eeeeee\", urgent = \"#ff4040\","
              " extra = \"#123456\" } }\n", f);
        fclose(f);
    }
    lane_palettepreview_set_keys(pp, (const char *const[]){ "bg", "accent", NULL }, 2);
    lane_palettepreview_draw(pp, &d, 0, 0, 200, 30);
    lane_palettepreview_free(pp);

    lane_palettepicker *pk = lane_palettepicker_new("/tmp", 34);
    CHECK(pk != NULL, "palettepicker new");
    lane_palettepicker_set_names(pk, (const char *const[]){ "ayu", "gruv" }, 2);
    CHECK(lane_palettepicker_count(pk) == 2, "palettepicker set_names");
    CHECK(pk->base->min_h == 68, "palettepicker min_h");
    CHECK(!lane_palettepicker_press(pk, 100, 1), "palettepicker fila invalida");
    CHECK(!lane_palettepicker_press(pk, 20, 2), "palettepicker boton 2");
    lane_palettepicker_set_select_cb(pk, cb_pal, NULL);
    CHECK(lane_palettepicker_press(pk, 20, 1), "palettepicker press fila 0");
    CHECK(select_hits == 1, "palettepicker cb");
    CHECK(lane_palettepicker_selected(pk) != NULL &&
          strcmp(lane_palettepicker_selected(pk), "ayu") == 0,
          "palettepicker selected");
    lane_palettepicker_press(pk, 40, 1);
    CHECK(strcmp(lane_palettepicker_selected(pk), "gruv") == 0,
          "palettepicker fila 1");
    lane_palettepicker_draw(pk, &d, 0, 0, 300);
    lane_palettepicker_free(pk);

    lane_logoutbutton *lb = lane_logoutbutton_new("Apagar", NULL, NULL,
                                                  120, 120);
    CHECK(lb != NULL, "logoutbutton new");
    CHECK(lb->base->w == 120, "logoutbutton size");
    lane_logoutbutton_set_colors(lb,
        lane_color_rgba(0, 0, 0, 1), lane_color_rgba(1, 0, 0, 1),
        lane_color_rgba(1, 1, 1, 1), lane_color_rgba(0, 0, 0, 1));
    lane_color border = lane_color_rgba(0.5, 0.5, 0.5, 1);
    lane_logoutbutton_set_border(lb, &border);
    lane_logoutbutton_set_wide(lb, 1);
    lane_logoutbutton_draw(lb, &d, 0, 0);
    lane_logoutbutton_set_wide(lb, 0);
    lane_logoutbutton_draw(lb, &d, 0, 0);
    lane_logoutbutton_set_hover_t(lb, 0.5);
    lane_logoutbutton_draw(lb, &d, 0, 0);
    CHECK(lane_logoutbutton_hover_t(lb) == 0.5, "logoutbutton hover_t");
    lane_logoutbutton_set_hover_t(lb, 2);
    CHECK(lane_logoutbutton_hover_t(lb) == 1.0, "logoutbutton hover_t clamp");
    CHECK(!lane_logoutbutton_press(lb, 0, 0, 2), "logoutbutton boton 2");
    lane_logoutbutton_free(lb);

    lane_actions *ac = lane_actions_new(140);
    CHECK(ac != NULL, "actions new");
    CHECK(lane_actions_add(ac, "Bloquear", "true", NULL) == 0, "actions add");
    CHECK(lane_actions_add(ac, "Duplicado", "true", NULL) == 0, "actions add 2");
    CHECK(lane_actions_count(ac) == 2, "actions count");
    CHECK(lane_actions_add(ac, NULL, "x", NULL) != 0, "actions add invalido");
    CHECK(!lane_actions_trigger(ac, 99), "actions trigger invalido");
    CHECK(lane_actions_trigger(ac, 0), "actions trigger ok");
    CHECK(strcmp(ac->feedback, "OK") == 0, "actions feedback ok");
    CHECK(ac->feedback_cur.r == ac->feedback_color.r, "actions color ok");
    lane_actions_set_run_fn(ac, run_cb, NULL);
    run_ok = 0;
    CHECK(!lane_actions_trigger(ac, 1), "actions run_fn fallo");
    CHECK(strcmp(ac->feedback, "Fallo") == 0, "actions feedback fallo");
    CHECK(ac->feedback_cur.r == ac->feedback_error_color.r,
          "actions color error");
    lane_actions_feedback(ac, "custom", 1);
    CHECK(strcmp(ac->feedback, "custom") == 0, "actions feedback custom");
    lane_actions_clear_feedback(ac);
    CHECK(ac->feedback[0] == '\0', "actions feedback clear");
    lane_actions_layout(ac, 0, 0, 300, 100);
    CHECK(ac->buttons[0]->x == 80, "actions botones centrados");
    ac->buttons[0]->on_click = NULL;
    CHECK(lane_actions_click(ac, 100, 10), "actions click dentro");
    CHECK(!lane_actions_click(ac, 5, 5), "actions click fuera");
    lane_actions_draw(ac, &d);
    lane_actions_free(ac);

    lane_draw_finish(&d);
    printf(fails ? "%d fallos\n" : "TODO OK\n", fails);
    return fails ? 1 : 0;
}
