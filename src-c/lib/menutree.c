#include "lane/menutree.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void mt_measure(lane_menutree *mt, lane_draw *d,
                       const lane_mt_menu *mm, double *w, double *h)
{
    double max_w = 0;
    for (int i = 0; i < mm->nitems; i++) {
        lane_mt_item *it = &mm->items[i];
        if (it->sep || !it->label) continue;
        double tw = 0, th = 0;
        lane_draw_text_extent(d, it->bold ? mt->font_bold : mt->font,
                              it->label, &tw, &th);
        if (tw > max_w) max_w = tw;
    }
    *w = max_w + mt->pad_x * 2 + mt->chevron_w;
    if (*w < mt->min_w) *w = mt->min_w;
    *h = mt->pad_y * 2;
    for (int i = 0; i < mm->nitems; i++)
        *h += mm->items[i].sep ? 1.0 : mt->item_h;
}

lane_mt_menu *lane_mt_menu_new(void)
{
    return calloc(1, sizeof(lane_mt_menu));
}

void lane_mt_menu_free(lane_mt_menu *mm)
{
    if (!mm) return;
    for (int i = 0; i < mm->nitems; i++) {
        free(mm->items[i].label);
        lane_mt_menu_free(mm->items[i].submenu);
    }
    free(mm->items);
    free(mm);
}

static lane_mt_item *mt_push(lane_mt_menu *mm)
{
    if (mm->nitems == mm->cap) {
        int ncap = mm->cap ? mm->cap * 2 : 8;
        lane_mt_item *ni = realloc(mm->items, (size_t)ncap * sizeof *ni);
        if (!ni) return NULL;
        mm->items = ni;
        mm->cap = ncap;
    }
    lane_mt_item *it = &mm->items[mm->nitems];
    memset(it, 0, sizeof *it);
    it->enabled = 1;
    mm->nitems++;
    return it;
}

lane_mt_item *lane_mt_add(lane_mt_menu *mm, const char *label, int id)
{
    if (!mm) return NULL;
    lane_mt_item *it = mt_push(mm);
    if (!it) return NULL;
    it->label = strdup(label ? label : "");
    if (!it->label) {
        mm->nitems--;
        return NULL;
    }
    it->id = id;
    return it;
}

lane_mt_item *lane_mt_add_sep(lane_mt_menu *mm)
{
    if (!mm) return NULL;
    lane_mt_item *it = mt_push(mm);
    if (!it) return NULL;
    it->sep = 1;
    return it;
}

void lane_mt_item_set_bold(lane_mt_item *it, int bold)
{
    if (it) it->bold = bold;
}

void lane_mt_item_set_header(lane_mt_item *it, int header)
{
    if (it) it->header = header;
}

void lane_mt_item_set_enabled(lane_mt_item *it, int enabled)
{
    if (it) it->enabled = enabled;
}

void lane_mt_item_set_color(lane_mt_item *it, lane_color c)
{
    if (!it) return;
    it->color = c;
    it->has_color = 1;
}

lane_mt_menu *lane_mt_item_submenu(lane_mt_item *it)
{
    if (!it) return NULL;
    if (!it->submenu) it->submenu = lane_mt_menu_new();
    return it->submenu;
}

lane_menutree *lane_menutree_new(void)
{
    lane_menutree *mt = calloc(1, sizeof *mt);
    if (!mt) return NULL;
    mt->item_h = 26;
    mt->pad_x = 14;
    mt->pad_y = 6;
    mt->min_w = 180;
    mt->chevron_w = 16;
    snprintf(mt->font, sizeof mt->font, "DejaVu Sans 10");
    snprintf(mt->font_bold, sizeof mt->font_bold, "DejaVu Sans Bold 10");
    mt->bg = lane_color_rgba(0.10, 0.10, 0.12, 1.0);
    mt->fg = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    mt->muted = lane_color_rgba(0.45, 0.45, 0.50, 1.0);
    mt->accent = lane_color_rgba(0.90, 0.71, 0.31, 1.0);
    mt->separator = lane_color_rgba(0.30, 0.30, 0.30, 1.0);
    return mt;
}

void lane_menutree_free(lane_menutree *mt)
{
    if (!mt) return;
    for (int i = 0; i < mt->nlevels; i++)
        lane_mt_menu_free(mt->levels[i].items);
    free(mt->levels);
    free(mt);
}

void lane_menutree_set_colors(lane_menutree *mt, lane_color bg,
                              lane_color fg, lane_color muted,
                              lane_color accent, lane_color separator)
{
    if (!mt) return;
    mt->bg = bg;
    mt->fg = fg;
    mt->muted = muted;
    mt->accent = accent;
    mt->separator = separator;
}

void lane_menutree_set_action_cb(lane_menutree *mt,
                                 void (*cb)(int id, void *ud), void *ud)
{
    if (!mt) return;
    mt->on_action = cb;
    mt->ud = ud;
}

void lane_menutree_set_close_cb(lane_menutree *mt,
                                void (*cb)(void *cud), void *cud)
{
    if (!mt) return;
    mt->on_close = cb;
    mt->cud = cud;
}

static void mt_update_bbox(lane_menutree *mt)
{
    double min_x = 1e9, min_y = 1e9, max_x = -1e9, max_y = -1e9;
    for (int i = 0; i < mt->nlevels; i++) {
        lane_mt_level *lv = &mt->levels[i];
        if (lv->x < min_x) min_x = lv->x;
        if (lv->y < min_y) min_y = lv->y;
        if (lv->x + lv->w > max_x) max_x = lv->x + lv->w;
        if (lv->y + lv->h > max_y) max_y = lv->y + lv->h;
    }
    mt->win_x = min_x;
    mt->win_y = min_y;
    mt->win_w = max_x - min_x;
    mt->win_h = max_y - min_y;
}

void lane_menutree_show(lane_menutree *mt, lane_draw *d, double x, double y,
                        lane_mt_menu *root, double parent_w,
                        double parent_h)
{
    if (!mt || !root) {
        lane_mt_menu_free(root);
        return;
    }
    lane_menutree_close(mt);

    mt->d = d;
    mt->parent_w = parent_w;
    mt->parent_h = parent_h;
    double w, h;
    mt_measure(mt, d, root, &w, &h);
    double px = x, py = y;
    if (px + w > parent_w - 4) px = parent_w - w - 4;
    if (py + h > parent_h - 4) py = parent_h - h - 4;
    if (px < 4) px = 4;
    if (py < 4) py = 4;

    mt->levels = malloc(sizeof(lane_mt_level));
    if (!mt->levels) {
        lane_mt_menu_free(root);
        return;
    }
    mt->cap = 1;
    mt->nlevels = 1;
    mt->levels[0].items = root;
    mt->levels[0].x = px;
    mt->levels[0].y = py;
    mt->levels[0].w = w;
    mt->levels[0].h = h;
    mt->hover_level = -1;
    mt->hover_idx = -1;
    mt->open = 1;
    mt_update_bbox(mt);
}

void lane_menutree_close(lane_menutree *mt)
{
    if (!mt || !mt->open) return;
    for (int i = 0; i < mt->nlevels; i++)
        lane_mt_menu_free(mt->levels[i].items);
    free(mt->levels);
    mt->levels = NULL;
    mt->nlevels = mt->cap = 0;
    mt->hover_level = -1;
    mt->hover_idx = -1;
    mt->open = 0;
    if (mt->on_close) mt->on_close(mt->cud);
}

int lane_menutree_is_open(const lane_menutree *mt)
{
    return mt ? mt->open : 0;
}

void lane_menutree_geometry(const lane_menutree *mt, double *x, double *y,
                            double *w, double *h)
{
    if (!mt) return;
    if (x) *x = mt->win_x;
    if (y) *y = mt->win_y;
    if (w) *w = mt->win_w;
    if (h) *h = mt->win_h;
}

static double mt_item_y0(const lane_mt_menu *mm, int idx, double item_h)
{
    double y = 0;
    for (int i = 0; i < idx; i++)
        y += mm->items[i].sep ? 1.0 : item_h;
    return y;
}

static int mt_open_submenu(lane_menutree *mt, int level_idx, int item_idx)
{
    lane_mt_level *plv = &mt->levels[level_idx];
    lane_mt_item *it = &plv->items->items[item_idx];
    if (!it->submenu) return 0;

    for (int i = mt->nlevels - 1; i > level_idx; i--) {
        lane_mt_menu_free(mt->levels[i].items);
        mt->nlevels--;
    }

    double sub_w, sub_h;
    mt_measure(mt, mt->d, it->submenu, &sub_w, &sub_h);
    double y1 = mt_item_y0(plv->items, item_idx, mt->item_h) + mt->pad_y
        + (it->sep ? 1.0 : mt->item_h);
    double nx = plv->x + plv->w - 4;
    double ny = plv->y + y1 - mt->item_h;
    if (ny < 4) ny = 4;
    if (nx + sub_w > mt->parent_w - 4) {
        nx = plv->x - sub_w + 4;
        if (nx < 4) nx = 4;
    }
    if (ny + sub_h > mt->parent_h - 4) {
        ny = mt->parent_h - sub_h - 4;
        if (ny < 4) ny = 4;
    }

    if (mt->nlevels == mt->cap) {
        int ncap = mt->cap * 2;
        lane_mt_level *nl = realloc(mt->levels,
                                    (size_t)ncap * sizeof *nl);
        if (!nl) return 0;
        mt->levels = nl;
        mt->cap = ncap;
    }
    lane_mt_level *lv = &mt->levels[mt->nlevels++];
    lv->items = it->submenu;
    it->submenu = NULL;
    lv->x = nx;
    lv->y = ny;
    lv->w = sub_w;
    lv->h = sub_h;
    mt_update_bbox(mt);
    return 1;
}

void lane_menutree_mouse_move(lane_menutree *mt, double mx, double my)
{
    if (!mt || !mt->open) return;
    double px = mx + mt->win_x;
    double py = my + mt->win_y;

    int hit_level = -1, hit_idx = -1;
    for (int li = mt->nlevels - 1; li >= 0 && hit_level < 0; li--) {
        lane_mt_level *lv = &mt->levels[li];
        if (px < lv->x || px >= lv->x + lv->w) continue;
        if (py < lv->y || py >= lv->y + lv->h) continue;
        hit_level = li;
        lane_mt_menu *mm = lv->items;
        double cy = lv->y + mt->pad_y;
        for (int i = 0; i < mm->nitems; i++) {
            double h = mm->items[i].sep ? 1.0 : mt->item_h;
            if (py >= cy && py < cy + h) {
                if (!mm->items[i].sep) hit_idx = i;
                break;
            }
            cy += h;
        }
        break;
    }

    if (hit_level == mt->hover_level && hit_idx == mt->hover_idx) return;
    mt->hover_level = hit_level;
    mt->hover_idx = hit_idx;

    if (hit_level >= 0) {
        lane_mt_item *it =
            &mt->levels[hit_level].items->items[hit_idx];
        if (it->submenu) {
            mt_open_submenu(mt, hit_level, hit_idx);
            return;
        }
        for (int i = mt->nlevels - 1; i > hit_level; i--) {
            lane_mt_menu_free(mt->levels[i].items);
            mt->nlevels--;
        }
        mt_update_bbox(mt);
    }
}

int lane_menutree_press(lane_menutree *mt, double mx, double my,
                        int button)
{
    if (!mt || !mt->open || button != 1) return 0;
    double px = mx + mt->win_x;
    double py = my + mt->win_y;

    int hit_level = -1, hit_idx = -1;
    for (int li = mt->nlevels - 1; li >= 0 && hit_level < 0; li--) {
        lane_mt_level *lv = &mt->levels[li];
        if (px < lv->x || px >= lv->x + lv->w) continue;
        if (py < lv->y || py >= lv->y + lv->h) continue;
        hit_level = li;
        lane_mt_menu *mm = lv->items;
        double cy = lv->y + mt->pad_y;
        for (int i = 0; i < mm->nitems; i++) {
            double h = mm->items[i].sep ? 1.0 : mt->item_h;
            if (py >= cy && py < cy + h) {
                if (!mm->items[i].sep) hit_idx = i;
                break;
            }
            cy += h;
        }
        break;
    }

    if (hit_level < 0 || hit_idx < 0) {
        lane_menutree_close(mt);
        return 1;
    }
    lane_mt_item *it = &mt->levels[hit_level].items->items[hit_idx];
    if (!it->enabled || it->submenu) return 1;
    int id = it->id;
    lane_menutree_close(mt);
    if (mt->on_action) mt->on_action(id, mt->ud);
    return 1;
}

int lane_menutree_key(lane_menutree *mt, const char *keyname)
{
    if (!mt || !mt->open || !keyname) return 0;
    if (strcmp(keyname, "Escape") == 0) {
        lane_menutree_close(mt);
        return 1;
    }
    return 0;
}

static void mt_draw_level(lane_menutree *mt, lane_mt_level *lv, lane_draw *d)
{
    double x = lv->x - mt->win_x, y = lv->y - mt->win_y;
    lane_draw_rect(d, x, y, lv->w, lv->h, mt->bg);
    lane_draw_rect_outline(d, x + 0.5, y + 0.5, lv->w - 1, lv->h - 1,
                           mt->separator, 1.0);
}

static void mt_draw_items(lane_menutree *mt, lane_mt_level *lv, int level_idx,
                          lane_draw *d)
{
    double x0 = lv->x - mt->win_x;
    double cy = lv->y - mt->win_y + mt->pad_y;
    lane_mt_menu *mm = lv->items;

    for (int i = 0; i < mm->nitems; i++) {
        lane_mt_item *it = &mm->items[i];
        if (it->sep) {
            lane_draw_rect(d, x0 + mt->pad_x, cy, lv->w - mt->pad_x * 2,
                           1.0, mt->separator);
            cy += 1.0;
            continue;
        }
        int is_hover = mt->hover_level == level_idx && mt->hover_idx == i;
        if (is_hover && it->enabled) {
            lane_color hl = mt->accent;
            hl.a = 0.25;
            lane_draw_rect(d, x0 + 4, cy, lv->w - 8, mt->item_h, hl);
        }
        lane_color color = it->has_color ? it->color : mt->fg;
        if (!it->enabled) color = mt->muted;

        double tw = 0, th = 0;
        const char *font = it->bold ? mt->font_bold : mt->font;
        lane_draw_text_extent(d, font, it->label ? it->label : "", &tw,
                              &th);
        double ty = cy + (mt->item_h - th) / 2;
        lane_draw_text(d, x0 + mt->pad_x, ty, font, color,
                       it->label ? it->label : "");

        if (it->submenu) {
            double cx = x0 + lv->w - mt->pad_x - 4;
            double ccy = cy + mt->item_h / 2;
            lane_draw_line(d, cx, ccy - 4, cx + 4, ccy, color, 1.4);
            lane_draw_line(d, cx + 4, ccy, cx, ccy + 4, color, 1.4);
        }
        cy += mt->item_h;
    }
}

void lane_menutree_draw(lane_menutree *mt, lane_draw *d)
{
    if (!mt || !mt->open || !d) return;
    for (int i = 0; i < mt->nlevels; i++)
        mt_draw_level(mt, &mt->levels[i], d);
    for (int i = 0; i < mt->nlevels; i++)
        mt_draw_items(mt, &mt->levels[i], i, d);
}
