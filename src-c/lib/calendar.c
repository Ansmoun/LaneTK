#include "lane/calendar.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *MONTHS[12] = {
    "Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio",
    "Julio", "Agosto", "Septiembre", "Octubre", "Noviembre", "Diciembre"
};
static const char *WEEKDAYS[7] = { "L", "M", "X", "J", "V", "S", "D" };

int lane_calendar_days_in_month(int year, int month)
{
    if (month < 1 || month > 12) return 30;
    if (month == 2) {
        int leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
        return leap ? 29 : 28;
    }
    if (month == 4 || month == 6 || month == 9 || month == 11) return 30;
    return 31;
}

int lane_calendar_first_dow_monday(int year, int month)
{
    struct tm t;
    memset(&t, 0, sizeof t);
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = 1;
    time_t tt = mktime(&t);
    if (tt == (time_t)-1) return 0;
    localtime_r(&tt, &t);
    return (t.tm_wday + 6) % 7;
}

lane_calendar *lane_calendar_new(double cell_w, double cell_h)
{
    lane_calendar *cal = calloc(1, sizeof *cal);
    if (!cal) return NULL;
    cal->base = lane_widget_new(NULL);
    if (!cal->base) { free(cal); return NULL; }
    cal->base->cud = cal;
    cal->cell_w = cell_w > 0 ? cell_w : 36;
    cal->cell_h = cell_h > 0 ? cell_h : 26;
    cal->header_h = 30;
    cal->weekday_h = 22;
    cal->pad = 14;

    time_t now = time(NULL);
    struct tm lt;
    localtime_r(&now, &lt);
    cal->today_year = lt.tm_year + 1900;
    cal->today_month = lt.tm_mon + 1;
    cal->today_day = lt.tm_mday;
    cal->view_year = cal->today_year;
    cal->view_month = cal->today_month;

    cal->width = cal->cell_w * 7 + cal->pad * 2;
    cal->height = cal->header_h + cal->weekday_h + cal->cell_h * 6
        + cal->pad * 2;
    cal->base->w = cal->width;
    cal->base->h = cal->height;
    cal->base->min_w = cal->base->max_w = cal->width;
    cal->base->min_h = cal->base->max_h = cal->height;

    cal->accent = lane_color_rgba(0.8, 0.6, 0.2, 1.0);
    cal->fg = lane_color_rgba(0.9, 0.9, 0.9, 1.0);
    cal->muted = lane_color_rgba(0.5, 0.5, 0.5, 1.0);
    cal->sep = lane_color_rgba(0.3, 0.3, 0.3, 1.0);
    cal->on_color = lane_color_rgba(0.1, 0.1, 0.1, 1.0);
    return cal;
}

void lane_calendar_free(lane_calendar *cal)
{
    if (!cal) return;
    if (cal->base) {
        cal->base->destroy = NULL;
        lane_widget_free(cal->base);
    }
    free(cal);
}

void lane_calendar_set_colors(lane_calendar *cal, lane_color accent,
                              lane_color fg, lane_color muted,
                              lane_color sep, lane_color on_color)
{
    if (!cal) return;
    cal->accent = accent;
    cal->fg = fg;
    cal->muted = muted;
    cal->sep = sep;
    cal->on_color = on_color;
}

void lane_calendar_prev_month(lane_calendar *cal)
{
    if (!cal) return;
    cal->view_month--;
    if (cal->view_month < 1) {
        cal->view_month = 12;
        cal->view_year--;
    }
}

void lane_calendar_next_month(lane_calendar *cal)
{
    if (!cal) return;
    cal->view_month++;
    if (cal->view_month > 12) {
        cal->view_month = 1;
        cal->view_year++;
    }
}

int lane_calendar_press(lane_calendar *cal, double mx, double my,
                        int button)
{
    if (!cal || button != 1) return 0;
    if (my < cal->pad || my >= cal->pad + cal->header_h) return 0;
    if (mx < cal->pad + 28) {
        lane_calendar_prev_month(cal);
        return 1;
    }
    if (mx > cal->width - cal->pad - 28) {
        lane_calendar_next_month(cal);
        return 1;
    }
    return 0;
}

static void calendar_center_text(lane_draw *d, const char *text,
                                 const char *font, double cx, double cy,
                                 lane_color col)
{
    double tw = 0, th = 0;
    lane_draw_text_extent(d, font, text, &tw, &th);
    lane_draw_text(d, cx - tw / 2, cy - th / 2 + th * 0.33, font, col, text);
}

void lane_calendar_draw(lane_calendar *cal, lane_draw *d,
                        double x, double y)
{
    if (!cal || !d) return;
    double pad = cal->pad;
    double cw = cal->cell_w, ch = cal->cell_h;

    char month_name[64];
    snprintf(month_name, sizeof month_name, "%s %d",
             MONTHS[cal->view_month - 1], cal->view_year);

    double hy = y + pad + cal->header_h / 2;
    calendar_center_text(d, month_name, "DejaVu Sans Bold 13",
                         x + cal->width / 2, hy, cal->fg);
    calendar_center_text(d, "\u25C0", "DejaVu Sans Bold 11",
                         x + pad + 14, hy, cal->muted);
    calendar_center_text(d, "\u25B6", "DejaVu Sans Bold 11",
                         x + cal->width - pad - 14, hy, cal->muted);

    lane_draw_rect(d, x + pad, y + pad + cal->header_h - 0.5,
                   cal->width - pad * 2, 1, cal->sep);

    double wd_y = y + pad + cal->header_h + cal->weekday_h / 2;
    for (int i = 0; i < 7; i++) {
        double cx = x + pad + i * cw + cw / 2;
        calendar_center_text(d, WEEKDAYS[i], "DejaVu Sans Bold 10",
                             cx, wd_y, cal->muted);
    }

    double grid_y0 = y + pad + cal->header_h + cal->weekday_h;
    lane_draw_rect(d, x + pad, grid_y0 - 0.5, cal->width - pad * 2, 1,
                   cal->sep);

    int first_dow = lane_calendar_first_dow_monday(cal->view_year,
                                                   cal->view_month);
    int dim = lane_calendar_days_in_month(cal->view_year, cal->view_month);
    int prev_m = cal->view_month - 1;
    int prev_y = cal->view_year;
    if (prev_m < 1) { prev_m = 12; prev_y--; }
    int prev_dim = lane_calendar_days_in_month(prev_y, prev_m);
    int is_today_month = (cal->today_year == cal->view_year
                          && cal->today_month == cal->view_month);

    for (int i = 0; i < 42; i++) {
        int col = i % 7;
        int row = i / 7;
        double cx = x + pad + col * cw + cw / 2;
        double cy = grid_y0 + row * ch + ch / 2;

        int day_num;
        lane_color color = cal->fg;
        int in_month = 0;
        if (i < first_dow) {
            day_num = prev_dim - first_dow + i + 1;
            color = cal->muted;
        } else if (i - first_dow + 1 > dim) {
            day_num = i - first_dow - dim + 1;
            color = cal->muted;
        } else {
            day_num = i - first_dow + 1;
            in_month = 1;
        }

        char num[16];
        snprintf(num, sizeof num, "%d", day_num);

        if (in_month && is_today_month && day_num == cal->today_day) {
            double bx = x + pad + col * cw + 3;
            double by = grid_y0 + row * ch + 2;
            lane_draw_rounded_rect(d, bx, by, cw - 6, ch - 4, 6,
                                   cal->accent);
            color = cal->on_color;
        }

        calendar_center_text(d, num, "DejaVu Sans 11", cx, cy, color);
    }
}
