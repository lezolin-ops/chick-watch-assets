#include "chick_player.h"
#include <string.h>

void chick_view_init(chick_view_t *v, lv_obj_t *parent)
{
    if (!v) return;
    memset(v, 0, sizeof(*v));
    v->img = lv_image_create(parent);
    lv_obj_set_clickable(v->img, false);
    lv_obj_set_scrollable(v->img, false);
    lv_obj_set_hidden(v->img, true);
}

void chick_view_sync(chick_view_t *v, chick_player_t *pl, int16_t pet_x, int16_t ground_y, float scale)
{
    if (!v || !v->img || !pl || !pl->pack) return;
    const chick_clip_meta_t *clip = chick_pack_get_clip(pl->pack, pl->clip_id);
    const uint8_t *buf = chick_player_front_buffer(pl);
    if (!clip || !buf) return;

    lv_image_dsc_t *d = &v->dsc;
    bool size_changed = (!v->has_dirty || v->last_w != clip->crop_w || v->last_h != clip->crop_h);
    d->header.magic = LV_IMAGE_HEADER_MAGIC;
    d->header.cf = LV_COLOR_FORMAT_RGB565A8;
    d->header.flags = 0;
    d->header.w = clip->crop_w;
    d->header.h = clip->crop_h;
    d->header.stride = (uint32_t)clip->crop_w * 2u;
    d->data_size = (uint32_t)clip->crop_w * (uint32_t)clip->crop_h * 3u;
    d->data = buf;

    int16_t sx = 0, sy = 0;
    chick_pack_screen_pos(clip, pet_x, ground_y, &sx, &sy);
    sx &= (int16_t)~1;
    sy &= (int16_t)~1;
    int32_t piv_x = (int32_t)pet_x - (int32_t)sx;
    int32_t piv_y = (int32_t)ground_y - (int32_t)sy;
    uint32_t lv_scale = (uint32_t)(scale * LV_SCALE_NONE + 0.5f);

    /* Suppress intermediate auto-invalidations (src/pivot/scale/pos) and issue one tight
     * transformed dirty-rect invalidation so far-meadow/shelter poses avoid redrawing empty padding. */
    lv_display_t *disp = lv_obj_get_display(v->img);
    if (disp) lv_display_enable_invalidation(disp, false);
    if (size_changed) {
        lv_image_set_src(v->img, d);
        v->last_w = clip->crop_w;
        v->last_h = clip->crop_h;
    }
    lv_image_set_pivot(v->img, piv_x, piv_y);
    lv_image_set_scale(v->img, lv_scale);
    lv_obj_set_pos(v->img, sx, sy);
    if (lv_obj_is_hidden(v->img)) lv_obj_set_hidden(v->img, false);
    if (disp) lv_display_enable_invalidation(disp, true);

    lv_area_t cur = {
        .x1 = (int32_t)sx + piv_x + ((int32_t)(-piv_x) * (int32_t)lv_scale) / 256 - 3,
        .y1 = (int32_t)sy + piv_y + ((int32_t)(-piv_y) * (int32_t)lv_scale) / 256 - 3,
        .x2 = (int32_t)sx + piv_x + (((int32_t)clip->crop_w - piv_x) * (int32_t)lv_scale) / 256 + 3,
        .y2 = (int32_t)sy + piv_y + (((int32_t)clip->crop_h - piv_y) * (int32_t)lv_scale) / 256 + 3,
    };
    if (cur.x1 < 0) cur.x1 = 0;
    if (cur.y1 < 0) cur.y1 = 0;
    if (cur.x2 > 409) cur.x2 = 409;
    if (cur.y2 > 501) cur.y2 = 501;

    lv_obj_t *parent = lv_obj_get_parent(v->img);
    lv_obj_t *target = parent ? parent : v->img;
    if (v->has_dirty) {
        if (cur.x1 <= v->dirty_prev.x2 + 4 && cur.x2 + 4 >= v->dirty_prev.x1 &&
            cur.y1 <= v->dirty_prev.y2 + 4 && cur.y2 + 4 >= v->dirty_prev.y1) {
            lv_area_t u = {
                .x1 = cur.x1 < v->dirty_prev.x1 ? cur.x1 : v->dirty_prev.x1,
                .y1 = cur.y1 < v->dirty_prev.y1 ? cur.y1 : v->dirty_prev.y1,
                .x2 = cur.x2 > v->dirty_prev.x2 ? cur.x2 : v->dirty_prev.x2,
                .y2 = cur.y2 > v->dirty_prev.y2 ? cur.y2 : v->dirty_prev.y2,
            };
            lv_obj_invalidate_area(target, &u);
        } else {
            lv_obj_invalidate_area(target, &v->dirty_prev);
            lv_obj_invalidate_area(target, &cur);
        }
    } else {
        lv_obj_invalidate_area(target, &cur);
    }
    v->dirty_prev = cur;
    v->has_dirty = true;
}
