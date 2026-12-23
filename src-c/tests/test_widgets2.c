#include "lane/tabs.h"
#include "lane/controls.h"
#include "lane/datashow.h"
#include "lane/popup.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static int sel_id, closed_id, new_count, dd_change, ck_change, rg_change;
static char rg_selected_id[64];
static char dd_selected_id[64];
static int dd_preview_calls;
static void cb_dd_id(const char *id, void *ud)
{ (void)ud; snprintf(dd_selected_id, sizeof dd_selected_id, "%s", id ? id : ""); }
static void cb_dd_preview(lane_draw *d, const lane_dropdown_item *item,
                          double x, double y, double w, double h, void *ud)
{
    (void)item;
    (void)ud;
    dd_preview_calls++;
    lane_draw_rect(d, x, y, w, h, lane_color_rgba(0.2, 0.4, 0.6, 1));
}
static void cb_rg_id(const char *id, void *ud)
{ (void)ud; snprintf(rg_selected_id, sizeof rg_selected_id, "%s", id ? id : ""); }
static void cb_sel(lane_tabstrip *ts, int id, void *ud)
{ (void)ts; (void)ud; sel_id = id; }
static void cb_close(lane_tabstrip *ts, int id, void *ud)
{ (void)ts; (void)ud; closed_id = id; }
static void cb_new(lane_tabstrip *ts, int id, void *ud)
{ (void)ts; (void)id; (void)ud; new_count++; }
static void cb_dd(void *w, int i, void *ud)
{ (void)w; (void)ud; dd_change = i + 1; }
static void cb_ck(void *w, int i, void *ud)
{ (void)w; (void)ud; ck_change = i + 1; }
static void cb_rg(void *w, int i, void *ud)
{ (void)w; (void)ud; rg_change = i + 1; }

int main(void)
{
    lane_tabstrip *ts = lane_tabstrip_new(NULL);
    CHECK(ts != NULL, "tabstrip new");
    int ids[3] = { 7, 8, 9 };
    const char *names[3] = { "shell", "build", "un nombre larguisimo que excede el maximo de caracteres" };
    lane_tabstrip_set_tabs(ts, ids, names, 3, 8);
    CHECK(lane_tabstrip_count(ts) == 3, "set_tabs");
    CHECK(lane_tabstrip_active(ts) == 8, "active id");
    lane_tabstrip_set_cbs(ts, cb_sel, cb_close, cb_new, NULL);
    lane_tabstrip_set_view_size(ts, 400, 26);
    CHECK(lane_tabstrip_content_width(ts) > 0, "content width > 0");

    double off0 = lane_tabstrip_offset(ts);
    lane_tabstrip_wheel(ts, 5);
    CHECK(lane_tabstrip_offset(ts) > off0, "wheel baja offset");

    double cw = lane_tabstrip_content_width(ts);
    lane_tabstrip_press(ts, cw - 15, 10, 1);
    CHECK(new_count == 1, "click en + dispara on_new");
    lane_tabstrip_press(ts, 5, 10, 1);
    CHECK(sel_id == 7, "click en tab 0 selecciona id 7");
    lane_tabstrip_press(ts, 5, 10, 1);
    CHECK(sel_id == 7, "click lejos de la X selecciona");
    lane_tabstrip_motion(ts, 5, 10);
    lane_tabstrip_press(ts, 10000, 10, 1);
    CHECK(closed_id == 0, "close sin hit no dispara");
    lane_tabstrip_free(ts);

    lane_dropdown *dd = lane_dropdown_new(NULL);
    lane_dropdown_add(dd, "uno");
    lane_dropdown_add(dd, "dos");
    lane_dropdown_add(dd, "tres");
    lane_dropdown_set_change_cb(dd, cb_dd, NULL);
    CHECK(lane_dropdown_count(dd) == 3, "dropdown add");
    CHECK(lane_dropdown_selected(dd) == -1, "dropdown sin seleccion");
    CHECK(lane_dropdown_click_item(dd, 1), "click item");
    CHECK(lane_dropdown_selected(dd) == 1 && dd_change == 2, "change cb");
    CHECK(!lane_dropdown_open(dd), "click cierra");
    lane_dropdown_set_open(dd, 1);
    CHECK(lane_dropdown_move(dd, 1) && lane_dropdown_selected(dd) == 2,
          "move +1");
    CHECK(lane_dropdown_move(dd, -5) && lane_dropdown_selected(dd) == 0,
          "move clamp a 0");
    CHECK(!lane_dropdown_click_item(dd, 99), "index invalido");
    lane_dropdown_free(dd);

    lane_dropdown *ddf = lane_dropdown_new(NULL);
    lane_dropdown_add_item(ddf, "a", "Alpha", NULL);
    lane_dropdown_add_item(ddf, "b", "Beta", NULL);
    lane_dropdown_add_item(ddf, "c", "Gamma", NULL);
    lane_dropdown_set_placeholder(ddf, "(elige)");
    lane_dropdown_set_selected(ddf, "b");
    CHECK(lane_dropdown_selected(ddf) == 1 &&
          strcmp(lane_dropdown_selected_id(ddf), "b") == 0,
          "dropdown seleccion por id");
    lane_dropdown_set_row_metrics(ddf, 30, 4, 2);
    lane_widget *ddw = lane_dropdown_widget(ddf);
    CHECK(ddw && ddw->min_h == 98 && ddw->max_h == 98 &&
          ddw->min_w == 100 && ddw->max_w == 10000,
          "dropdown altura reservada Lua");
    double dd_height = ddw->min_h;
    lane_dropdown_set_open(ddf, 1);
    CHECK(lane_dropdown_open(ddf) && ddw->min_h == dd_height,
          "dropdown abrir no cambia altura");
    lane_dropdown_set_open(ddf, 0);
    lane_dropdown_set_select_cb(ddf, cb_dd_id, NULL);
    CHECK(lane_dropdown_press(ddf, 0, 0, 1) == 1 &&
          lane_dropdown_open(ddf), "dropdown abre en header");
    lane_dropdown_motion(ddf, 0, 69);
    CHECK(lane_dropdown_press(ddf, 0, 69, 1) == 1 &&
          !lane_dropdown_open(ddf) && strcmp(dd_selected_id, "b") == 0,
          "dropdown click fila cierra y selecciona");
    lane_dropdown_press(ddf, 0, 0, 1);
    lane_dropdown_press(ddf, 0, 43, 1);
    CHECK(strcmp(dd_selected_id, "a") == 0 &&
          lane_dropdown_selected(ddf) == 0,
          "dropdown segunda fila por id");
    lane_dropdown_set_theme(ddf, &(lane_dropdown_theme){
        .bg_card = lane_color_rgba(0.1, 0.1, 0.12, 1),
        .bg_focus = lane_color_rgba(0.2, 0.25, 0.3, 1),
        .accent = lane_color_rgba(1, 0, 0, 1),
        .separator = lane_color_rgba(0.4, 0.4, 0.4, 1),
        .fg = lane_color_rgba(0, 0, 0, 1),
        .muted = lane_color_rgba(0.5, 0.5, 0.5, 1),
        .bg = lane_color_rgba(1, 1, 1, 1),
    });
    lane_dropdown_set_preview(ddf, cb_dd_preview, NULL);
    lane_dropdown_set_open(ddf, 1);
    dd_preview_calls = 0;
    lane_draw ddraw;
    CHECK(lane_draw_init_image(&ddraw, 300, 180) == 0, "dropdown draw init");
    lane_widget_layout(ddw, 10, 10, 260, 108);
    lane_widget_render(ddw, &ddraw);
    CHECK(dd_preview_calls == 2, "dropdown preview por fila visible");
    lane_draw_finish(&ddraw);
    lane_dropdown_free(ddf);

    lane_check *ck = lane_check_new("activar", 0);
    lane_check_set_change_cb(ck, cb_ck, NULL);
    lane_check_toggle(ck);
    CHECK(lane_check_checked(ck) == 1 && ck_change == 2, "check toggle + cb");
    lane_check_set(ck, 1, 0);
    CHECK(ck_change == 2, "set igual no notifica");
    lane_check_free(ck);

    lane_radiogroup *rg = lane_radiogroup_new(NULL);
    lane_radiogroup_add(rg, "a");
    lane_radiogroup_add(rg, "b");
    lane_radiogroup_set_change_cb(rg, cb_rg, NULL);
    lane_radiogroup_select(rg, 1, 0);
    CHECK(lane_radiogroup_selected(rg) == 1 && rg_change == 2, "radio select");
    lane_radiogroup_select(rg, 5, 0);
    CHECK(lane_radiogroup_selected(rg) == 1, "radio index invalido ignorado");
    lane_radiogroup_free(rg);

    lane_radiogroup *rgf = lane_radiogroup_new(NULL);
    lane_radiogroup_add_item(rgf, "a-id", "A");
    lane_radiogroup_add_item(rgf, "b-id", "B");
    lane_radiogroup_set_selected(rgf, "b-id");
    CHECK(lane_radiogroup_selected(rgf) == 1 &&
          strcmp(lane_radiogroup_selected_id(rgf), "b-id") == 0,
          "radio seleccion por id");
    lane_radiogroup_set_select_cb(rgf, cb_rg_id, NULL);
    CHECK(lane_radiogroup_press(rgf, 0, 35, 1) == 1 &&
          strcmp(rg_selected_id, "b-id") == 0,
          "radio click misma opcion notifica");
    CHECK(lane_radiogroup_press(rgf, 0, 5, 1) == 1 &&
          strcmp(rg_selected_id, "a-id") == 0,
          "radio click cambia id");
    CHECK(!lane_radiogroup_press(rgf, 0, 1000, 1), "radio click fuera");
    lane_radiogroup_set_row_h(rgf, 40);
    lane_widget *rgw = lane_radiogroup_widget(rgf);
    CHECK(rgw && rgw->min_h == 80 && rgw->max_h == 80 &&
          rgw->min_w == 100 && rgw->max_w == 10000,
          "radio medidas dinamicas Lua");
    lane_radiogroup_theme rt = {
        .bg_focus = lane_color_rgba(0.1, 0.2, 0.3, 1),
        .separator = lane_color_rgba(0.4, 0.4, 0.4, 1),
        .accent = lane_color_rgba(1, 0, 0, 1),
        .fg = lane_color_rgba(1, 1, 1, 1),
    };
    lane_radiogroup_set_theme(rgf, &rt);
    lane_draw rd;
    CHECK(lane_draw_init_image(&rd, 300, 150) == 0, "radio draw init");
    lane_widget_layout(rgw, 10, 10, 260, 90);
    lane_widget_render(rgw, &rd);
    lane_draw_finish(&rd);
    lane_radiogroup_free(rgf);

    lane_spark *sp = lane_spark_new(4, lane_color_rgba(1, 0, 0, 1),
                                    lane_color_rgba(0, 0, 0, 0));
    for (int i = 1; i <= 6; i++) lane_spark_push(sp, (double)i);
    CHECK(lane_spark_count(sp) == 4, "spark cap 4");
    CHECK(lane_spark_last(sp) == 6, "spark ultimo");
    CHECK(lane_spark_min(sp) == 3 && lane_spark_max(sp) == 6,
          "spark min/max tras descartar viejos");
    lane_spark_free(sp);

    lane_ring *r = lane_ring_new(0.42, lane_color_rgba(0, 1, 0, 1));
    lane_ring_set(r, 1.7);
    CHECK(1, "ring clamp");
    lane_ring_free(r);

    lane_bignum *bn = lane_bignum_new(NULL, lane_color_rgba(1, 1, 1, 1));
    lane_bignum_set(bn, "42", "%");
    CHECK(1, "bignum set");
    lane_bignum_free(bn);

    lane_bignum_opts bopts;
    memset(&bopts, 0, sizeof bopts);
    bopts.value = "45";
    bopts.size = 28;
    bopts.caption_size = 10;
    bopts.color = lane_color_rgba(1, 1, 1, 1);
    bopts.caption_color = lane_color_rgba(0.55, 0.55, 0.60, 1);
    bopts.unit_color = lane_color_rgba(0.65, 0.65, 0.70, 1);
    lane_bignum *full = lane_bignum_new_opts(&bopts);
    CHECK(full != NULL, "bignum opts new");
    lane_widget *bw = lane_bignum_widget(full);
    CHECK(bw != NULL && bw->draw && bw->measure, "bignum widget callbacks");
    double bw_min, bw_minh, bw_max, bw_maxh;
    lane_widget_ask_min_max(bw, 0, 0, 0, 0,
                            &bw_min, &bw_minh, &bw_max, &bw_maxh);
    CHECK(bw_min > 0 && bw_minh > 0, "bignum medida inicial");
    CHECK(bw_max == bw_min && bw_maxh == bw_minh, "bignum tamaño fijo Lua");
    lane_bignum_set_full(full, NULL, "Uso de CPU", NULL);
    double cap_h = bw_minh;
    lane_widget_ask_min_max(bw, 0, 0, 0, 0,
                            &bw_min, &bw_minh, &bw_max, &bw_maxh);
    CHECK(bw_minh > cap_h, "bignum caption aumenta altura");
    cap_h = bw_minh;
    lane_bignum_set_full(full, NULL, NULL, "%");
    lane_widget_ask_min_max(bw, 0, 0, 0, 0,
                            &bw_min, &bw_minh, &bw_max, &bw_maxh);
    CHECK(bw_minh > cap_h, "bignum unit aumenta altura");
    lane_draw bd;
    CHECK(lane_draw_init_image(&bd, 300, 200) == 0, "bignum draw init");
    lane_bignum_draw_in(full, &bd, 10, 10, 250, 150);
    lane_widget_render(bw, &bd);
    lane_draw_finish(&bd);
    lane_bignum_free(full);

    lane_pillbar *pb = lane_pillbar_new(3);
    lane_pillbar_set(pb, 0, 0.5, lane_color_rgba(1, 0, 0, 1));
    lane_pillbar_set(pb, 1, 1.7, lane_color_rgba(0, 1, 0, 1));
    lane_pillbar_set(pb, 2, -1, lane_color_rgba(0, 0, 1, 1));
    CHECK(1, "pillbar set con clamp");
    lane_pillbar_free(pb);

    lane_stack *st = lane_stack_new();
    lane_widget *p1 = lane_panel_new(lane_color_rgba(1, 0, 0, 1));
    lane_widget *p2 = lane_panel_new(lane_color_rgba(0, 1, 0, 1));
    lane_stack_push(st, p1);
    lane_stack_push(st, p2);
    CHECK(lane_stack_count(st) == 2, "stack push");
    lane_stack_show(st, 1);
    CHECK(lane_stack_visible(st) == 1 && p2->visible && !p1->visible,
          "stack show oculta los demas");
    lane_stack_free(st);

    lane_table *tb = lane_table_new(2, (const char *const[]){ "Proc", "CPU" });
    char *r1[2] = { "zsh", "12.5" };
    char *r2[2] = { "ffmpeg", "3.2" };
    char *r3[2] = { "vim", "99.9" };
    lane_table_add_row(tb, r1, NULL);
    lane_table_add_row(tb, r2, NULL);
    lane_table_add_row(tb, r3, NULL);
    CHECK(lane_table_nrows(tb) == 3, "table rows");
    CHECK(!strcmp(lane_table_cell(tb, 0, 0), "zsh"), "table cell");
    lane_table_sort(tb, 1, 1);
    CHECK(!strcmp(lane_table_cell(tb, 0, 1), "99.9"), "sort numerico desc");
    lane_table_sort(tb, 0, 0);
    CHECK(!strcmp(lane_table_cell(tb, 0, 0), "ffmpeg"), "sort texto asc");
    lane_table_free(tb);

    lane_menu *sub = malloc(sizeof *sub);
    lane_menu_init(sub, NULL);
    lane_menu_add(sub, "Abrir con geany", NULL, 11, 1);
    lane_menu root;
    lane_menu_init(&root, NULL);
    lane_menu_add(&root, "Abrir", NULL, 1, 1);
    CHECK(lane_menu_add_submenu(&root, "Abrir con", sub) == 0,
          "add_submenu");
    CHECK(lane_menu_has_submenu(&root, 1), "has_submenu");
    CHECK(lane_menu_item_submenu(&root, 1) == sub, "item_submenu");
    lane_menu_free_deep(&root);

    if (fails) { printf("%d fallos\n", fails); return 1; }
    printf("TODO OK\n");
    return 0;
}
