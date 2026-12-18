#include "lane/dualspark.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

lane_dualspark *lane_dualspark_new(int samples)
{
    lane_dualspark *ds = calloc(1, sizeof *ds);
    if (!ds) return NULL;
    ds->base = lane_widget_new(NULL);
    ds->base->anim_kind = LANE_ANIM_KIND_DUALSPARK;
    ds->base->anim_target = ds;
    if (!ds->base) { free(ds); return NULL; }
    ds->base->cud = ds;
    ds->samples = samples > 0 ? samples : 60;
    if (lane_history_init(&ds->history_a, ds->samples) != 0) {
        lane_widget_free(ds->base);
        free(ds);
        return NULL;
    }
    if (lane_history_init(&ds->history_b, ds->samples) != 0) {
        lane_history_free(&ds->history_a);
        lane_widget_free(ds->base);
        free(ds);
        return NULL;
    }
    ds->color_a = lane_color_rgba(0x8e / 255.0, 0xc0 / 255.0, 0x7c / 255.0, 1.0);
    ds->color_b = lane_color_rgba(0xe0 / 255.0, 0x60 / 255.0, 0x60 / 255.0, 1.0);
    ds->fill_a = 1;
    ds->fill_b = 0;
    ds->auto_max = 1;
    ds->floor_max = 0;
    ds->alpha = 1.0;
    ds->reveal = 1.0;
    ds->tail = 1.0;
    ds->scroll = 0.0;
    return ds;
}

void lane_dualspark_free(lane_dualspark *ds)
{
    if (!ds) return;
    lane_history_free(&ds->history_a);
    lane_history_free(&ds->history_b);
    if (ds->base) {
        ds->base->destroy = NULL;
        lane_widget_free(ds->base);
    }
    free(ds);
}

void lane_dualspark_set_colors(lane_dualspark *ds, lane_color a, lane_color b,
                               int fill_a, int fill_b)
{
    if (!ds) return;
    ds->color_a = a;
    ds->color_b = b;
    ds->fill_a = fill_a;
    ds->fill_b = fill_b;
}

void lane_dualspark_set_range(lane_dualspark *ds, double vmin, double vmax,
                              int has_min, int has_max)
{
    if (!ds) return;
    ds->has_min_v = has_min;
    ds->has_max_v = has_max;
    if (has_min) ds->min_v = vmin;
    if (has_max) ds->max_v = vmax;
    if (vmax <= vmin && has_min && has_max) ds->auto_max = 0;
}

void lane_dualspark_set_floor_max(lane_dualspark *ds, double floor_max)
{
    if (ds) ds->floor_max = floor_max > 0 ? floor_max : 0;
}

void lane_dualspark_set_axis(lane_dualspark *ds, double width,
                             const char *format, int grid)
{
    if (!ds) return;
    ds->axis_width = width > 0 ? width : 0;
    if (format)
        snprintf(ds->axis_format, sizeof ds->axis_format, "%s", format);
    else
        ds->axis_format[0] = '\0';
    ds->grid = grid;
}

void lane_dualspark_push_a(lane_dualspark *ds, double v)
{
    if (!ds) return;
    lane_history_push(&ds->history_a, v);
    ds->tail = 1;
    ds->scroll = 0;
}

void lane_dualspark_push_b(lane_dualspark *ds, double v)
{
    if (!ds) return;
    lane_history_push(&ds->history_b, v);
}

void lane_dualspark_clear(lane_dualspark *ds)
{
    if (!ds) return;
    lane_history_clear(&ds->history_a);
    lane_history_clear(&ds->history_b);
}

void lane_dualspark_set_anim(lane_dualspark *ds, double alpha,
                             double reveal, double tail, double scroll)
{
    if (!ds) return;
    ds->alpha = alpha;
    ds->reveal = reveal;
    ds->tail = tail;
    ds->scroll = scroll;
}

static void dualspark_range(lane_dualspark *ds, double *vmin_out,
                            double *vmax_out)
{
    double vmin = ds->has_min_v ? ds->min_v : 0;
    double vmax = ds->has_max_v ? ds->max_v : 0;

    if (ds->auto_max) {
        vmax = 0;
        int any = 0;
        const double *da = lane_history_data(&ds->history_a);
        const double *db = lane_history_data(&ds->history_b);
        for (int i = 0; i < ds->history_a.count; i++)
            if (!any || da[i] > vmax) { vmax = da[i]; any = 1; }
        for (int i = 0; i < ds->history_b.count; i++)
            if (!any || db[i] > vmax) { vmax = db[i]; any = 1; }
        if (!any) vmax = ds->floor_max;
        if (vmax < ds->floor_max) vmax = ds->floor_max;
        vmax = vmax * 1.10;
    }

    if (vmax <= vmin) vmax = vmin + 1;
    *vmin_out = vmin;
    *vmax_out = vmax;
}

void lane_dualspark_draw(lane_dualspark *ds, lane_draw *d,
                         double x, double y, double w, double h)
{
    if (!ds || !d) return;
    if (w < 4 || h < 4) return;

    double ax = ds->axis_width;
    double sx = x + ax;
    double sy = y;
    double sw = w - ax;
    double sh = h;

    double vmin, vmax;
    dualspark_range(ds, &vmin, &vmax);

    if (ds->grid) {
        lane_color grid_c = lane_color_rgba(0x3c / 255.0, 0x38 / 255.0,
                                            0x36 / 255.0, 0.5);
        for (int i = 1; i <= 3; i++) {
            double gy = sy + (sh / 4) * i;
            lane_draw_line(d, sx, gy, sx + sw, gy, grid_c, 1);
        }
    }

    if (ds->axis_format[0]) {
        char top[32], bot[32];
        snprintf(top, sizeof top, ds->axis_format, floor(vmax));
        snprintf(bot, sizeof bot, ds->axis_format, floor(vmin));
        double th = 0;
        lane_draw_text_extent(d, "DejaVu Sans 8", top, NULL, &th);
        lane_color axis_c = lane_color_rgba(0.55, 0.55, 0.55, 1.0);
        lane_draw_text(d, x, sy, "DejaVu Sans 8", axis_c, top);
        lane_draw_text(d, x, sy + sh - th, "DejaVu Sans 8", axis_c, bot);
    }

    int na = lane_history_count(&ds->history_a);
    int nb = lane_history_count(&ds->history_b);

    if (na >= 2)
        lane_gsparkline(d, sx, sy, sw, sh,
                        lane_history_data(&ds->history_a), na,
                        ds->color_a, ds->fill_a, 1.5,
                        vmin, vmax, 1, 1,
                        ds->alpha, ds->reveal, ds->tail, ds->scroll,
                        ds->samples);

    if (nb >= 2)
        lane_gsparkline(d, sx, sy, sw, sh,
                        lane_history_data(&ds->history_b), nb,
                        ds->color_b, ds->fill_b, 1.5,
                        vmin, vmax, 1, 1,
                        ds->alpha, ds->reveal, 1.0, 0.0,
                        ds->samples);

    if (na < 2 && nb < 2) {
        lane_color c = lane_color_rgba(0.45, 0.45, 0.45, 1.0);
        lane_draw_text(d, sx + 8, sy + sh / 2 - 6, "DejaVu Sans 9", c,
                       "Recolectando...");
    }
}
