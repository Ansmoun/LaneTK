#ifndef LANE_SCREENS_H
#define LANE_SCREENS_H

typedef struct {
    char name[64];
    int x, y, w, h;
    int primary;
} lane_screen;

int lane_screens_parse(const char *xrandr_out, lane_screen *out, int max);
int lane_screens_list(lane_screen *out, int max);
void lane_screens_invalidate(void);
int lane_screens_at(const lane_screen *list, int n, int cx, int cy);
void lane_screens_center(const lane_screen *s, int *cx, int *cy);
int lane_screens_primary(const lane_screen *list, int n);

#endif
