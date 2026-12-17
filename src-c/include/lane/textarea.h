#ifndef LANE_TEXTAREA_H
#define LANE_TEXTAREA_H

#include "lane/draw.h"

typedef struct {
    char *buf;
    size_t len, cap;
    size_t cur;
    double scroll_x, scroll_y;
    char font_desc[64];
    lane_color fg, bg, cursor;
    int modified;
} lane_textarea;

void lane_textarea_init(lane_textarea *t, const char *font_desc,
                        lane_color fg, lane_color bg);
void lane_textarea_free(lane_textarea *t);

int lane_textarea_load(lane_textarea *t, const char *path);
int lane_textarea_save(const lane_textarea *t, const char *path);

void lane_textarea_insert(lane_textarea *t, const char *text);
void lane_textarea_key(lane_textarea *t, unsigned keysym);

void lane_textarea_draw(lane_textarea *t, lane_draw *d,
                        double x, double y, double w, double h);

size_t lane_textarea_line_count(const lane_textarea *t);
size_t lane_textarea_cursor_line(const lane_textarea *t);
size_t lane_textarea_cursor_col(const lane_textarea *t);

#endif
