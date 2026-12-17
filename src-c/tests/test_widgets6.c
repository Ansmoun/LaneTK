#include "lane/closebutton.h"
#include "lane/sidebar.h"
#include "lane/calendar.h"
#include "lane/gallery.h"
#include "lane/barrow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, clicked;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static void cb_click(lane_widget *w, double x, double y, void *ud)
{
    (void)w; (void)x; (void)y; (void)ud;
    clicked++;
}
static void cb_select(const char *path, void *ud)
{
    (void)ud;
    clicked = (int)strlen(path);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    lane_draw d;
    if (lane_draw_init_image(&d, 400, 400) != 0) {
        printf("FALLA: init image\n");
        return 1;
    }

    CHECK(lane_calendar_days_in_month(2024, 2) == 29, "cal biciesto");
    CHECK(lane_calendar_days_in_month(2023, 2) == 28, "cal no biciesto");
    CHECK(lane_calendar_days_in_month(2024, 4) == 30, "cal abril 30");
    CHECK(lane_calendar_days_in_month(2024, 12) == 31, "cal diciembre 31");
    CHECK(lane_calendar_first_dow_monday(2024, 1) == 0, "cal 1-ene-2024 lunes");
    CHECK(lane_calendar_first_dow_monday(2024, 12) == 6, "cal 1-dic-2024 domingo");

    lane_calendar *cal = lane_calendar_new(0, 0);
    CHECK(cal != NULL, "cal new");
    CHECK(cal->cell_w == 36 && cal->header_h == 30, "cal defaults");
    CHECK(cal->view_year == cal->today_year, "cal vista = hoy");
    int vm = cal->view_month, vy = cal->view_year;
    lane_calendar_prev_month(cal);
    CHECK(cal->view_month == (vm == 1 ? 12 : vm - 1), "cal mes anterior");
    CHECK(cal->view_year == (vm == 1 ? vy - 1 : vy), "cal anio retrocede");
    lane_calendar_next_month(cal);
    CHECK(cal->view_month == vm && cal->view_year == vy, "cal mes siguiente");
    CHECK(!lane_calendar_press(cal, 20, 400, 1), "cal click fuera header");
    CHECK(!lane_calendar_press(cal, 20, 20, 2), "cal click boton 2");
    CHECK(lane_calendar_press(cal, 20, 20, 1), "cal click flecha izq");
    CHECK(cal->view_month == (vm == 1 ? 12 : vm - 1), "cal nav prev");
    lane_calendar_next_month(cal);
    CHECK(lane_calendar_press(cal, cal->width - 20, 20, 1),
          "cal click flecha der");
    CHECK(cal->view_month == (vm == 12 ? 1 : vm + 1), "cal nav next");
    lane_calendar_draw(cal, &d, 0, 0);
    lane_calendar_free(cal);

    lane_closebutton *cb = lane_closebutton_new(24, cb_click, NULL);
    CHECK(cb != NULL, "closebutton new");
    CHECK(cb->base->w == 24, "closebutton size");
    lane_closebutton_set_hover(cb, 1);
    lane_closebutton_draw(cb, &d, 10, 10);
    lane_closebutton_set_hover(cb, 0);
    lane_closebutton_set_pressed(cb, 1);
    lane_closebutton_draw(cb, &d, 10, 10);
    lane_closebutton_set_pressed(cb, 0);
    lane_closebutton_draw(cb, &d, 10, 10);
    CHECK(!lane_closebutton_press(cb, 5, 5, 2), "closebutton boton 2");
    CHECK(!lane_closebutton_press(cb, 30, 5, 1), "closebutton fuera");
    CHECK(clicked == 0, "closebutton sin click");
    CHECK(lane_closebutton_press(cb, 5, 5, 1), "closebutton click");
    CHECK(clicked == 1, "closebutton cb");
    lane_closebutton_free(cb);

    lane_sidebaritem *hdr = lane_sidebaritem_new("h1", "SESION", 1, 0, 26);
    CHECK(hdr != NULL, "sidebar header new");
    lane_sidebaritem_set_selected(hdr, 1);
    CHECK(!hdr->selected, "sidebar header no seleccionable");
    CHECK(!lane_sidebaritem_press(hdr, 5, 5, 1), "sidebar header no click");
    lane_sidebaritem_draw(hdr, &d, 0, 0, 200);
    lane_sidebaritem_free(hdr);

    lane_sidebaritem *si = lane_sidebaritem_new("net", "Red", 0, 12, 30);
    CHECK(si != NULL, "sidebar item new");
    CHECK(strcmp(lane_sidebaritem_id(si), "net") == 0, "sidebar id");
    lane_sidebaritem_set_colors(si,
        lane_color_rgba(1, 0, 0, 1), lane_color_rgba(0, 0, 0, 1),
        lane_color_rgba(0.5, 0.5, 0.5, 1), lane_color_rgba(1, 1, 1, 1),
        lane_color_rgba(0.2, 0.2, 0.2, 1));
    lane_sidebaritem_set_selected(si, 1);
    CHECK(si->selected, "sidebar seleccionado");
    lane_sidebaritem_set_hover(si, 1);
    lane_sidebaritem_draw(si, &d, 0, 0, 200);
    lane_sidebaritem_set_hover(si, 0);
    lane_sidebaritem_set_selected(si, 0);
    si->on_click = cb_click;
    CHECK(lane_sidebaritem_press(si, 5, 5, 1), "sidebar click");
    CHECK(clicked == 2, "sidebar cb");
    lane_sidebaritem_free(si);

    lane_barrow *motors = lane_barrow_new_motors(40, 14);
    CHECK(motors != NULL, "motors new");
    CHECK(motors->pct_width == 0 && motors->detail_width == 0,
          "motors sin pct ni detalle");
    CHECK(lane_barrow_add_row(motors, "fan", "FAN", NULL) == 0, "motors add");
    lane_barrow_set(motors, "fan", 0.4, 1, NULL);
    CHECK(motors->rows[0].pct_value == 0.4, "motors set");
    lane_barrow_draw(motors, &d, 0, 0, 200, 40);
    lane_barrow_free(motors);

    lane_gallery *g = lane_gallery_new(110, 6);
    CHECK(g != NULL, "gallery new");
    CHECK(lane_gallery_add(g, "/tmp/a.png", "/tmp/lane_test_px.png") == 0,
          "gallery add");
    CHECK(lane_gallery_add(g, "/tmp/b.png", NULL) == 0, "gallery add 2");
    CHECK(lane_gallery_add(g, "/tmp/c.png", NULL) == 0, "gallery add 3");
    CHECK(lane_gallery_count(g) == 3, "gallery count");
    lane_gallery_set_colors(g,
        lane_color_rgba(1, 0, 0, 1), lane_color_rgba(0, 1, 0, 1),
        lane_color_rgba(0, 0, 1, 1));
    lane_gallery_set_select_cb(g, cb_select, NULL);
    lane_gallery_layout(g, 0, 0, 400);
    CHECK(g->cols == 3, "gallery cols");
    CHECK(lane_gallery_index_at(g, 50, 50) == 0, "gallery hit item 0");
    CHECK(lane_gallery_index_at(g, 200, 50) == 1, "gallery hit item 1");
    CHECK(lane_gallery_index_at(g, 50, 200) == -1, "gallery hit fila vacia");
    CHECK(lane_gallery_index_at(g, 112, 50) == -1, "gallery hit gap");
    lane_gallery_set_hover(g, 1);
    clicked = 0;
    lane_gallery_click(g, 1);
    CHECK(clicked > 0, "gallery cb select");
    CHECK(lane_gallery_selected(g) != NULL &&
          strcmp(lane_gallery_selected(g), "/tmp/b.png") == 0,
          "gallery selected");
    lane_gallery_click(g, -1);
    lane_gallery_click(g, 99);
    lane_gallery_draw(g, &d);
    lane_gallery_free(g);

    lane_draw_finish(&d);
    printf(fails ? "%d fallos\n" : "TODO OK\n", fails);
    return fails ? 1 : 0;
}
