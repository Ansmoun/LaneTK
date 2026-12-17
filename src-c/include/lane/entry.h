#ifndef LANE_ENTRY_H
#define LANE_ENTRY_H

#include "lane/widget.h"

typedef struct lane_entry lane_entry;

typedef void (*lane_entry_event_fn)(lane_entry *e, void *ud);

struct lane_entry {
    lane_widget *base;

    char *text;
    int cap, len;
    int cursor_pos;
    int focused;
    int mask;
    char *placeholder;

    char font_desc[64];
    double padding_x, padding_y;
    double corner_radius;
    lane_color color_text, color_cursor, color_bg, color_border,
        color_selection, color_placeholder;
    int has_bg, has_border, has_placeholder_color;

    int sel_start, sel_end;

    lane_entry_event_fn on_submit;
    lane_entry_event_fn on_cancel;
    lane_entry_event_fn on_change;
    lane_entry_event_fn on_up;
    lane_entry_event_fn on_down;
    void *event_ud;
};

lane_entry *lane_entry_new(const char *font_desc);
void lane_entry_free(lane_entry *e);

void lane_entry_set_text(lane_entry *e, const char *t);
const char *lane_entry_text(const lane_entry *e);
void lane_entry_set_placeholder(lane_entry *e, const char *p);
void lane_entry_set_mask(lane_entry *e, int mask);
void lane_entry_set_focused(lane_entry *e, int v);
int lane_entry_focused(const lane_entry *e);

void lane_entry_set_colors(lane_entry *e, lane_color text, lane_color cursor,
                           lane_color bg, lane_color border);
void lane_entry_set_padding(lane_entry *e, double px, double py);
void lane_entry_set_events(lane_entry *e, lane_entry_event_fn submit,
                           lane_entry_event_fn cancel,
                           lane_entry_event_fn change,
                           lane_entry_event_fn up, lane_entry_event_fn down,
                           void *ud);

int lane_entry_key(lane_entry *e, uint32_t keysym, uint32_t unicode);
void lane_entry_select_all(lane_entry *e);
void lane_entry_clear_selection(lane_entry *e);
void lane_entry_draw(lane_entry *e, lane_draw *d, double x, double y,
                     double w, double h, int blink_phase);

#endif
