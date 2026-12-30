#pragma once
/* Dirty-rect LVGL overlay for Day Coop food bowl grain heap & falling grain particles.
 * Zero full-screen invalidations; hidden (early-out) when not in CHICK_WORLD_COOP_DAY. */
#include "lvgl.h"
#include "chick_feed.h"

typedef struct {
    lv_obj_t *layer;
    const chick_feed_t *feed;
    uint8_t prev_level;
    bool prev_active;
    bool has_particles_dirty;
    lv_area_t particles_prev;
} chick_feed_view_t;

static void feed_box(lv_layer_t *l, int x, int y, int w, int h, int r, uint32_t color, int opa)
{
    if (opa <= 0 || w <= 0 || h <= 0) return;
    if (opa > 255) opa = 255;
    lv_area_t a = { x, y, x + w - 1, y + h - 1 };
    if (a.x2 < l->_clip_area.x1 || a.x1 > l->_clip_area.x2 ||
        a.y2 < l->_clip_area.y1 || a.y1 > l->_clip_area.y2) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    d.bg_opa = (lv_opa_t)opa;
    d.radius = r;
    lv_draw_rect(l, &d, &a);
}

static void feed_view_draw_cb(lv_event_t *e)
{
    chick_feed_view_t *v = (chick_feed_view_t *)lv_event_get_user_data(e);
    if (!v || !v->feed || v->feed->scene != CHICK_WORLD_COOP_DAY) return;
    const chick_feed_t *f = v->feed;
    lv_layer_t *l = lv_event_get_layer(e);

    /* Golden grain mound inside the yellow bowl rim at (CHICK_FEED_BOWL_X, CHICK_FEED_BOWL_Y). */
    const int bx = CHICK_FEED_BOWL_X;
    const int by = CHICK_FEED_BOWL_Y - 12;
    if (f->food_level >= 1u) {
        int w = f->food_level == 1u ? 42 : (f->food_level == 2u ? 52 : 58);
        int h = f->food_level == 1u ? 10 : (f->food_level == 2u ? 16 : 22);
        int top_y = by - h / 2 - (int)(f->food_level - 1u) * 3;
        feed_box(l, bx - w / 2, top_y + 2, w, h, LV_RADIUS_CIRCLE, 0xd49628, 255);
        feed_box(l, bx - w / 2 + 2, top_y, w - 4, h - 2, LV_RADIUS_CIRCLE, 0xf2bf48, 255);
        /* Seed texture highlights */
        feed_box(l, bx - 12, top_y + 2, 7, 4, LV_RADIUS_CIRCLE, 0xffe484, 255);
        feed_box(l, bx + 4,  top_y + 3, 8, 4, LV_RADIUS_CIRCLE, 0xffea96, 255);
        if (f->food_level >= 2u) {
            feed_box(l, bx - 4, top_y - 1, 9, 5, LV_RADIUS_CIRCLE, 0xfff0aa, 255);
        }
        if (f->food_level >= 3u) {
            feed_box(l, bx - 16, top_y + 6, 6, 4, LV_RADIUS_CIRCLE, 0xffe27a, 255);
            feed_box(l, bx + 11, top_y + 6, 6, 4, LV_RADIUS_CIRCLE, 0xffe27a, 255);
        }
    }

    /* Falling golden grains when user taps the bowl to refill. */
    for (uint8_t i = 0; i < f->grain_count; ++i) {
        const chick_feed_grain_t *g = &f->grains[i];
        int opa = 255 - (int)((uint32_t)g->age_ms * 180u / (g->life_ms ? g->life_ms : 1u));
        int gx = (int)(g->x + 0.5f);
        int gy = (int)(g->y + 0.5f);
        feed_box(l, gx - 2, gy - 2, 5, 4, LV_RADIUS_CIRCLE, 0xf2c249, opa);
        feed_box(l, gx - 1, gy - 1, 3, 2, LV_RADIUS_CIRCLE, 0xfff0a6, opa);
    }
}

static inline void chick_feed_view_init(chick_feed_view_t *v, lv_obj_t *parent, const chick_feed_t *feed)
{
    memset(v, 0, sizeof(*v));
    v->feed = feed;
    v->layer = lv_obj_create(parent);
    lv_obj_remove_style_all(v->layer);
    lv_obj_set_size(v->layer, 410, 502);
    lv_obj_set_pos(v->layer, 0, 0);
    lv_obj_set_clickable(v->layer, false);
    lv_obj_set_scrollable(v->layer, false);
    lv_obj_add_event_cb(v->layer, feed_view_draw_cb, LV_EVENT_DRAW_MAIN, v);
}

static inline void chick_feed_view_sync(chick_feed_view_t *v)
{
    if (!v || !v->layer || !v->feed) return;
    const chick_feed_t *f = v->feed;
    bool active = (f->scene == CHICK_WORLD_COOP_DAY);
    lv_area_t bowl = {
        CHICK_FEED_BOWL_X - 36, CHICK_FEED_BOWL_Y - 40,
        CHICK_FEED_BOWL_X + 36, CHICK_FEED_BOWL_Y + 8
    };

    if (!active) {
        if (v->prev_active) {
            lv_obj_invalidate_area(v->layer, &bowl);
            if (v->has_particles_dirty) lv_obj_invalidate_area(v->layer, &v->particles_prev);
        }
        v->prev_active = false;
        v->has_particles_dirty = false;
        return;
    }

    if (!v->prev_active || f->food_level != v->prev_level) {
        lv_obj_invalidate_area(v->layer, &bowl);
        v->prev_level = f->food_level;
    }
    v->prev_active = true;

    bool has_p = false;
    lv_area_t cur = { 0, 0, 0, 0 };
    for (uint8_t i = 0; i < f->grain_count; ++i) {
        int gx = (int)(f->grains[i].x + 0.5f);
        int gy = (int)(f->grains[i].y + 0.5f);
        int x1 = gx - 4, y1 = gy - 4, x2 = gx + 4, y2 = gy + 4;
        if (x1 < 0) x1 = 0;
        if (y1 < 0) y1 = 0;
        if (x2 > 409) x2 = 409;
        if (y2 > 501) y2 = 501;
        if (!has_p) {
            cur = (lv_area_t){ x1, y1, x2, y2 };
            has_p = true;
        } else {
            if (x1 < cur.x1) cur.x1 = x1;
            if (y1 < cur.y1) cur.y1 = y1;
            if (x2 > cur.x2) cur.x2 = x2;
            if (y2 > cur.y2) cur.y2 = y2;
        }
    }
    if (v->has_particles_dirty) lv_obj_invalidate_area(v->layer, &v->particles_prev);
    if (has_p) lv_obj_invalidate_area(v->layer, &cur);
    v->particles_prev = cur;
    v->has_particles_dirty = has_p;
}
