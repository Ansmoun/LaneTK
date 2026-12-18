#ifndef LANE_WIDGET_H
#define LANE_WIDGET_H

#include "lane/draw.h"

typedef struct lane_widget lane_widget;

typedef void (*lane_widget_draw_fn)(lane_widget *w, lane_draw *d);
typedef void (*lane_widget_click_fn)(lane_widget *w, double x, double y, void *ud);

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
};

lane_widget *lane_widget_new(lane_widget_draw_fn draw);
void lane_widget_free(lane_widget *w);
void lane_widget_add_child(lane_widget *parent, lane_widget *child);
lane_widget *lane_widget_hit(lane_widget *w, double x, double y);
int lane_widget_click(lane_widget *root, double x, double y);
void lane_widget_render(lane_widget *root, lane_draw *d);

lane_widget *lane_panel_new(lane_color bg);
lane_widget *lane_label_new(const char *font_desc, lane_color color, const char *text);
void lane_label_set_text(lane_widget *label, const char *text);
const char *lane_label_get_text(lane_widget *label);
lane_widget *lane_button_simple_new(lane_color bg, lane_color fg, const char *font_desc, const char *text, lane_widget_click_fn cb, void *ud);

#endif
