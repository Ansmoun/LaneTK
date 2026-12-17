#include "lane/tabbedpanel.h"
#include "lane/tabsbar.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lane/draw.h"
#include "lane/golden.h"

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static lane_widget *factory_visited;
static char factory_last_id[32];
static int start_calls, stop_calls;

static lane_widget *test_factory(const char *id, void *ud)
{
    (void)ud;
    factory_visited = lane_widget_new(NULL);
    snprintf(factory_last_id, sizeof factory_last_id, "%s", id);
    return factory_visited;
}

static void test_start(const char *id, lane_widget *page, void *ud)
{
    (void)id; (void)page; (void)ud;
    start_calls++;
}

static void test_stop(const char *id, lane_widget *page, void *ud)
{
    (void)id; (void)page; (void)ud;
    stop_calls++;
}

static int select_calls;
static char select_last[32];

static void test_select(const char *id, void *ud)
{
    (void)ud;
    select_calls++;
    snprintf(select_last, sizeof select_last, "%s", id);
}

int main(void)
{
    lane_draw d;
    lane_draw_init_image(&d, 300, 200);

    lane_tabbedpanel *tp = lane_tabbedpanel_new(0);
    CHECK(tp != NULL);
    lane_tabbedpanel_set_factory(tp, test_factory, NULL);
    lane_tabbedpanel_set_lifecycle(tp, test_start, test_stop, NULL);
    CHECK(lane_tabbedpanel_add(tp, "t1", "Terminal", "terminal", &d) == 0);
    CHECK(lane_tabbedpanel_add(tp, "t2", "Editor", "editor", &d) == 0);
    CHECK(lane_tabbedpanel_add(tp, "t1", "dup", NULL, &d) != 0);
    CHECK(lane_tabbedpanel_count(tp) == 2);

    lane_tabbedpanel_select(tp, "t1");
    CHECK(start_calls == 1);
    CHECK(stop_calls == 0);
    CHECK(strcmp(lane_tabbedpanel_active(tp), "t1") == 0);
    CHECK(strcmp(factory_last_id, "t1") == 0);
    CHECK(factory_visited != NULL);
    CHECK(lane_tabbedpanel_page(tp, "t1") == factory_visited);

    lane_widget *page1 = factory_visited;
    factory_visited = NULL;
    lane_tabbedpanel_select(tp, "t2");
    CHECK(stop_calls == 1);
    CHECK(start_calls == 2);
    CHECK(strcmp(factory_last_id, "t2") == 0);
    lane_widget *page2 = factory_visited;
    factory_visited = NULL;
    CHECK(page1 != page2);

    lane_tabbedpanel_layout(tp, 0, 0, 300, 200);
    CHECK(page2->y > 0);
    CHECK(page2->w == 300);

    lane_tabbedpanel_draw(tp, &d);
    cairo_surface_flush(d.surface);

    CHECK(lane_tabbedpanel_press(tp, 5, 5, 1) == 1);
    CHECK(lane_tabbedpanel_press(tp,
                                 tp->tabs->items[1].x + 2, 5, 1) == 1);
    CHECK(select_calls == 0);
    CHECK(strcmp(lane_tabbedpanel_active(tp), "t2") == 0);
    CHECK(lane_tabbedpanel_press(tp, 5, 5, 3) == 0);

    lane_tabbedpanel_hover(tp, 5, 5);
    lane_tabbedpanel_leave(tp);
    lane_tabbedpanel_free(tp);

    lane_tabsbar *tb = lane_tabsbar_new(1);
    CHECK(tb != NULL);
    CHECK(lane_tabsbar_add(tb, "a", "uno", "terminal", &d) == 0);
    CHECK(lane_tabsbar_add(tb, "b", "dos", NULL, &d) == 0);
    CHECK(lane_tabsbar_add(tb, "a", "dup", NULL, &d) != 0);
    CHECK(lane_tabsbar_count(tb) == 2);
    CHECK(strcmp(lane_tabsbar_active(tb), "a") == 0);
    lane_tabsbar_set_select_cb(tb, test_select, NULL);
    lane_tabsbar_layout(tb, 0, 0, 200, 24);
    CHECK(tb->items[0].w > 0);
    lane_tabsbar_draw(tb, &d);
    CHECK(lane_tabsbar_press(tb, tb->items[1].x + 2, 12, 1) == 1);
    CHECK(select_calls == 1);
    CHECK(strcmp(select_last, "b") == 0);
    lane_tabsbar_hover(tb, tb->items[0].x + 2, 12);
    lane_tabsbar_leave(tb);
    lane_tabsbar_set_colors(tb,
                            lane_color_rgba(0, 0, 0, 1),
                            lane_color_rgba(1, 1, 1, 1),
                            lane_color_rgba(0.1, 0.1, 0.1, 1),
                            lane_color_rgba(0.5, 0.5, 0.5, 1));
    lane_tabsbar_draw(tb, &d);
    lane_tabsbar_free(tb);

    lane_draw_finish(&d);
    printf("%d/%d checks OK\n", checks - failures, checks);
    return failures ? 1 : 0;
}
