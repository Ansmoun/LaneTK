#ifndef LANE_CALENDAR_H
#define LANE_CALENDAR_H

#include "lane/widget.h"

typedef struct lane_calendar lane_calendar;

struct lane_calendar {
    lane_widget *base;
    double cell_w, cell_h, header_h, weekday_h, pad;
    int today_year, today_month, today_day;
    int view_year, view_month;
    double width, height;
    lane_color accent, fg, muted, sep, on_color;
};

lane_calendar *lane_calendar_new(double cell_w, double cell_h);
void lane_calendar_free(lane_calendar *cal);

void lane_calendar_set_colors(lane_calendar *cal, lane_color accent,
                              lane_color fg, lane_color muted,
                              lane_color sep, lane_color on_color);
void lane_calendar_prev_month(lane_calendar *cal);
void lane_calendar_next_month(lane_calendar *cal);
int lane_calendar_press(lane_calendar *cal, double mx, double my,
                        int button);
int lane_calendar_days_in_month(int year, int month);
int lane_calendar_first_dow_monday(int year, int month);

void lane_calendar_draw(lane_calendar *cal, lane_draw *d,
                        double x, double y);

#endif
