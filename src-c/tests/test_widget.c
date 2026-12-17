#include "lane/textarea.h"
#include "lane/popup.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_textarea_basic(void)
{
    lane_textarea t;
    lane_textarea_init(&t, "DejaVu Sans Mono 11",
                       lane_color_rgba(1, 1, 1, 1),
                       lane_color_rgba(0, 0, 0, 1));

    lane_textarea_insert(&t, "hola");
    lane_textarea_insert(&t, "\n");
    lane_textarea_insert(&t, "mundo");
    assert(t.len == 10);
    assert(strcmp(t.buf, "hola\nmundo") == 0);
    assert(lane_textarea_line_count(&t) == 2);
    assert(lane_textarea_cursor_line(&t) == 2);
    assert(lane_textarea_cursor_col(&t) == 5);
    assert(t.modified == 1);

    lane_textarea_key(&t, 0xff51);
    lane_textarea_key(&t, 0xff51);
    assert(lane_textarea_cursor_col(&t) == 3);
    lane_textarea_key(&t, 0xff52);
    assert(lane_textarea_cursor_line(&t) == 1);
    assert(lane_textarea_cursor_col(&t) == 3);
    lane_textarea_key(&t, 0xff53);
    assert(t.cur == 4);
    lane_textarea_key(&t, 0xff57);
    assert(t.cur == 4);
    lane_textarea_key(&t, 0xff50);
    assert(t.cur == 0);
    lane_textarea_key(&t, 0xff57);
    assert(t.cur == 4);
    lane_textarea_key(&t, 0xff53);
    assert(t.cur == 5);
    lane_textarea_key(&t, 0xff57);
    assert(t.cur == t.len);
    lane_textarea_key(&t, 0xffff);
    assert(t.cur == t.len);
    lane_textarea_key(&t, 0xff08);
    assert(strcmp(t.buf, "hola\nmund") == 0);

    t.modified = 0;
    assert(lane_textarea_save(&t, "/tmp/lane_ta_test.txt") == 0);
    lane_textarea_free(&t);

    lane_textarea u;
    lane_textarea_init(&u, NULL, lane_color_rgba(0, 0, 0, 1),
                       lane_color_rgba(1, 1, 1, 1));
    assert(lane_textarea_load(&u, "/tmp/lane_ta_test.txt") == 0);
    assert(u.len == 9);
    assert(strcmp(u.buf, "hola\nmund") == 0);
    assert(lane_textarea_load(&u, "/tmp/no-existe-lane-xyz") == -1);
    lane_textarea_free(&u);
    remove("/tmp/lane_ta_test.txt");

    printf("OK textarea\n");
}

static void test_textarea_utf8(void)
{
    lane_textarea t;
    lane_textarea_init(&t, NULL, lane_color_rgba(0, 0, 0, 1),
                       lane_color_rgba(0, 0, 0, 1));
    lane_textarea_insert(&t, "ño");
    assert(t.cur == t.len);
    lane_textarea_key(&t, 0xff08);
    assert(strcmp(t.buf, "ñ") == 0);
    lane_textarea_key(&t, 0xff08);
    assert(t.len == 0);
    lane_textarea_key(&t, 0xff08);
    assert(t.len == 0);
    lane_textarea_free(&t);
    printf("OK textarea utf8\n");
}

static void test_menu(void)
{
    lane_menu m;
    lane_menu_init(&m, NULL);

    assert(lane_menu_add(&m, "abrir", "Ctrl+O", 1, 1) == 0);
    assert(lane_menu_add(&m, "guardar", NULL, 2, 1) == 0);
    assert(lane_menu_add(&m, "deshacer", NULL, 3, 0) == 0);
    assert(lane_menu_count(&m) == 3);

    assert(lane_menu_selected_id(&m) == -1);
    lane_menu_move(&m, 1);
    assert(lane_menu_selected_id(&m) == 1);
    lane_menu_move(&m, 1);
    assert(lane_menu_selected_id(&m) == 2);
    lane_menu_move(&m, 1);
    assert(lane_menu_selected_id(&m) == -1);
    lane_menu_move(&m, 1);
    assert(lane_menu_selected_id(&m) == -1);
    lane_menu_move(&m, -5);
    assert(lane_menu_selected_id(&m) == 1);
    lane_menu_move(&m, 2);
    assert(lane_menu_selected_id(&m) == -1);

    lane_menu_select_at(&m, 1);
    assert(lane_menu_selected_id(&m) == 2);
    lane_menu_select_at(&m, 2);
    assert(lane_menu_selected_id(&m) == -1);
    assert(lane_menu_item_at(&m, 0.5, 24) == 0);
    assert(lane_menu_item_at(&m, 30, 24) == 1);
    assert(lane_menu_item_at(&m, -5, 24) == -1);
    assert(lane_menu_item_at(&m, 999, 24) == -1);

    lane_menu_clear(&m);
    assert(lane_menu_count(&m) == 0);
    assert(lane_menu_add(&m, "x", NULL, 9, 1) == 0);
    lane_menu_free(&m);
    printf("OK menu\n");
}

int main(void)
{
    test_textarea_basic();
    test_textarea_utf8();
    test_menu();
    printf("test_widget TODO OK\n");
    return 0;
}
