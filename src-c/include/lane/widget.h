#ifndef LANE_WIDGET_H
#define LANE_WIDGET_H

#include <stdint.h>
#include "lane/draw.h"

typedef struct lane_widget lane_widget;
struct lane_win;

typedef void (*lane_widget_draw_fn)(lane_widget *w, lane_draw *d);
typedef void (*lane_widget_click_fn)(lane_widget *w, double x, double y, void *ud);
typedef void (*lane_widget_layout_fn)(lane_widget *w, double x0, double y0,
                                      double x1, double y1);
typedef void (*lane_widget_measure_fn)(const lane_widget *w, double minw,
                                       double minh, double maxw, double maxh,
                                       double *out_minw, double *out_minh,
                                       double *out_maxw, double *out_maxh);
typedef void (*lane_widget_mouse_move_fn)(lane_widget *w, double x, double y,
                                          void *ud);
typedef void (*lane_widget_mouse_button_fn)(lane_widget *w, double x, double y,
                                            int button, void *ud);
typedef void (*lane_widget_wheel_fn)(lane_widget *w, int direction, void *ud);
typedef int (*lane_widget_key_fn)(lane_widget *w, uint32_t keysym,
                                  const char *text, unsigned mods,
                                  int pressed, void *ud);
typedef void (*lane_widget_state_fn)(lane_widget *w, int value, void *ud);

/* Tipo de animacion de entrada que intro dispara sobre el widget
 * (widgets/intro.lua). RING y SPARK sin widget C todavia. */
typedef enum {
    LANE_ANIM_KIND_NONE = 0,
    LANE_ANIM_KIND_RING,
    LANE_ANIM_KIND_SPARK,
    LANE_ANIM_KIND_DUALSPARK,
    LANE_ANIM_KIND_BARROW,
    LANE_ANIM_KIND_KV
} lane_anim_kind;

#define LANE_INTRO_MAX_HANDLES 16

struct lane_widget {
    double x, y, w, h;
    double min_w, min_h, max_w, max_h;
    int visible;
    lane_widget_draw_fn draw;
    lane_widget_click_fn on_click;
    void *ud;
    void *cud;
    void (*destroy)(lane_widget *w);
    lane_widget **children;
    int nchildren, capchildren;

    /* intro: tipo de entrada, struct concreto y handles activos
     * (lane_anim*, gestionados por lane_intro_*). */
    lane_anim_kind anim_kind;
    void *anim_target;
    void *intro_handles[LANE_INTRO_MAX_HANDLES];
    int nintro_handles;
    int intro_pending;

    /* Semantica de lib/area.lua: arbol, layout y estado de interaccion. */
    struct lane_widget *parent;
    struct lane_win *window;
    lane_widget_layout_fn layout;
    lane_widget_measure_fn measure;
    lane_widget_mouse_move_fn on_mouse_move;
    lane_widget_mouse_button_fn on_mouse_press;
    lane_widget_mouse_button_fn on_mouse_release;
    lane_widget_wheel_fn on_wheel;
    lane_widget_key_fn on_key;
    lane_widget_state_fn on_hover;
    lane_widget_state_fn on_press;
    lane_widget_state_fn on_focus;
    void *event_ud;
    int hover;
    int pressed;
    int focused;
    int hover_visual;
    int pressed_visual;
};

lane_widget *lane_widget_new(lane_widget_draw_fn draw);
void lane_widget_free(lane_widget *w);
void lane_widget_add_child(lane_widget *parent, lane_widget *child);
lane_widget *lane_widget_hit(lane_widget *w, double x, double y);
int lane_widget_click(lane_widget *root, double x, double y);
void lane_widget_render(lane_widget *root, lane_draw *d);

void lane_widget_set_window(lane_widget *w, struct lane_win *window);
void lane_widget_layout(lane_widget *w, double x0, double y0,
                        double x1, double y1);
void lane_widget_ask_min_max(const lane_widget *w, double minw, double minh,
                             double maxw, double maxh, double *out_minw,
                             double *out_minh, double *out_maxw,
                             double *out_maxh);
void lane_widget_get_rect(const lane_widget *w, double *x0, double *y0,
                          double *x1, double *y1);
double lane_widget_get_width(const lane_widget *w);
double lane_widget_get_height(const lane_widget *w);
void lane_widget_damage(lane_widget *w);
void lane_widget_invalidate_layout(lane_widget *w);
void lane_widget_set_hover(lane_widget *w, int value);
void lane_widget_set_pressed(lane_widget *w, int value);
void lane_widget_set_focused(lane_widget *w, int value);

lane_widget *lane_panel_new(lane_color bg);
lane_widget *lane_label_new(const char *font_desc, lane_color color, const char *text);
void lane_label_set_text(lane_widget *label, const char *text);
const char *lane_label_get_text(lane_widget *label);
lane_widget *lane_button_simple_new(lane_color bg, lane_color fg, const char *font_desc, const char *text, lane_widget_click_fn cb, void *ud);

#endif
