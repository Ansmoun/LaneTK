#include "lane/card.h"
#include "lane/pills.h"
#include "lane/pillrow.h"
#include "lane/group.h"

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
    if (lane_draw_init_image(&d, 400, 200) != 0) {
        printf("FALLA: init image\n");
        return 1;
    }

    lane_widget *content = lane_widget_new(NULL);
    content->min_w = content->max_w = 100;
    content->min_h = content->max_h = 50;
    lane_card *card = lane_card_new("Titulo", content, 10, 8);
    CHECK(card != NULL, "card new");
    CHECK(card->content == content, "card content");
    lane_card_measure_title(card, &d);
    CHECK(card->title_w > 0 && card->title_block_h > 0, "card titulo medido");
    lane_card_set_title(card, "<b>markup</b>");
    CHECK(card->title_is_markup, "card titulo markup detectado");
    lane_card_set_title(card, NULL);
    lane_card_measure_title(card, &d);
    CHECK(card->title_w == 0 && card->title_block_h == 0, "card sin titulo");
    lane_card_set_title(card, "T2");
    lane_color border = lane_color_rgba(1, 0, 0, 1);
    lane_card_set_border(card, &border);
    CHECK(card->has_border, "card border");
    lane_card_set_border(card, NULL);
    CHECK(!card->has_border, "card border off");
    lane_card_set_min_size(card, 200, 80);
    CHECK(card->min_width == 200 && card->min_height == 80, "card min size");
    lane_card_layout(card, 5, 5, 300, 120);
    CHECK(card->base->w == 300, "card layout base");
    CHECK(content->x == 15 && content->y == 15, "card contenido en padding");
    CHECK(content->w == 280 && content->h == 100, "card contenido tamano");
    lane_card_draw(card, &d);
    lane_card_free(card);

    lane_pills *pills = lane_pills_new(6, 8, 3);
    CHECK(pills != NULL, "pills new");
    lane_color green = lane_color_rgba(0, 1, 0, 1);
    CHECK(lane_pills_add(pills, "ok", "ACTIVO", &green) == 0, "pills add");
    CHECK(lane_pills_add(pills, "ok", "dup", NULL) != 0, "pills id duplicado");
    CHECK(lane_pills_add(pills, "temp", "42C", NULL) == 0, "pills add 2");
    CHECK(lane_pills_count(pills) == 2, "pills count");
    lane_pills_measure(pills, &d);
    CHECK(pills->min_w > 0 && pills->min_h > 0, "pills measure");
    double w01 = pills->items[0].w;
    lane_pills_set(pills, "ok", "INACTIVO", &d);
    CHECK(pills->items[0].w > w01, "pills set re-mide");
    CHECK(strcmp(pills->items[0].text, "INACTIVO") == 0, "pills texto");
    CHECK(lane_pills_set(pills, "nope", "x", NULL) != 0, "pills set invalido");
    lane_pills_set_color(pills, "temp", &green);
    CHECK(pills->items[1].has_color, "pills set_color");
    lane_pills_layout(pills, 0, 0, 400, 40);
    CHECK(pills->items[0].x == 0, "pills layout primera");
    CHECK(pills->items[1].x == pills->items[0].w + 6, "pills layout gap");
    CHECK(pills->items[0].y > 0, "pills centrada vertical");
    lane_pills_draw(pills, &d);
    lane_pills_free(pills);

    lane_pillrow *pr = lane_pillrow_new(6, 8, 3);
    CHECK(pr != NULL, "pillrow new");
    lane_color amber = lane_color_rgba(1, 0.7, 0, 1);
    CHECK(lane_pillrow_add(pr, "bat", "BAT", "85%", &amber) == 0, "pillrow add");
    CHECK(lane_pillrow_add(pr, "bat", "dup", NULL, NULL) != 0, "pillrow duplicado");
    CHECK(lane_pillrow_add(pr, "cpu", "CPU", NULL, NULL) == 0, "pillrow add 2");
    CHECK(pr->items[1].value && strcmp(pr->items[1].value, "--") == 0,
          "pillrow valor default --");
    CHECK(lane_pillrow_count(pr) == 2, "pillrow count");
    lane_pillrow_measure(pr, &d);
    CHECK(pr->min_w > 0 && pr->min_h > 0, "pillrow measure");
    CHECK(lane_pillrow_set(pr, "bat", "90%", &amber, &d) == 0, "pillrow set");
    CHECK(strcmp(pr->items[0].value, "90%") == 0, "pillrow valor");
    CHECK(lane_pillrow_set(pr, "nope", "x", NULL, NULL) != 0, "pillrow set invalido");
    lane_pillrow_set_color(pr, "cpu", &amber);
    CHECK(pr->items[1].has_color, "pillrow set_color");
    lane_pillrow_layout(pr, 0, 0, 400, 30);
    CHECK(pr->items[0].x == 0, "pillrow layout x");
    CHECK(pr->items[0].y > 0, "pillrow centrada");
    CHECK(pr->items[1].x == pr->items[0].w + 6, "pillrow gap");
    lane_pillrow_draw(pr, &d);
    lane_pillrow_free(pr);

    lane_draw_finish(&d);
    printf(fails ? "%d fallos\n" : "TODO OK\n", fails);
    return fails ? 1 : 0;
}
