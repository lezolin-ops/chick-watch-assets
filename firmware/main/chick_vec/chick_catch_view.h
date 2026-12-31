#pragma once
/* LVGL overlay renderer for the butterfly / firefly catching mini-game.
 * Draws onto a single full-screen non-clickable layer; hidden when idle (zero redraw cost). */
#include "lvgl.h"
#include "chick_catch.h"
#include <math.h>

typedef struct {
    lv_obj_t *layer;
    const chick_catch_t *catch_rt;
    const chick_fsm_t *fsm;
    lv_area_t bug_prev;
    lv_area_t part_prev;
    lv_area_t badge_prev;
    uint8_t badge_combo;
    bool badge_firefly;
    bool badge_fading;
    bool has_bug;
    bool has_part;
    bool has_badge;
    bool has_dirty;
} chick_catch_view_t;

static inline bool catch_hits(const lv_area_t *clip, int x1, int y1, int x2, int y2)
{
    return !(x2 < clip->x1 || x1 > clip->x2 || y2 < clip->y1 || y1 > clip->y2);
}

static void catch_area_union(lv_area_t *dst, bool *has, int x1, int y1, int x2, int y2)
{
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > 409) x2 = 409;
    if (y2 > 501) y2 = 501;
    if (x1 > x2 || y1 > y2) return;
    if (!*has) {
        dst->x1 = x1; dst->y1 = y1; dst->x2 = x2; dst->y2 = y2;
        *has = true;
    } else {
        if (x1 < dst->x1) dst->x1 = x1;
        if (y1 < dst->y1) dst->y1 = y1;
        if (x2 > dst->x2) dst->x2 = x2;
        if (y2 > dst->y2) dst->y2 = y2;
    }
}

static bool catch_bug_bounds(const chick_catch_t *c, lv_area_t *out)
{
    bool has = false;
    if (c->bug_visible && c->bug_opa > 0) {
        int cx = (int)(c->bug_x + 0.5f);
        int cy = (int)(c->bug_y + 0.5f);
        catch_area_union(out, &has, cx - 38, cy - 32, cx + 38, cy + 32);
        if (c->firefly) {
            int tx = cx - (int)(c->bug_vx * 0.11f);
            int ty = cy - (int)(c->bug_vy * 0.11f);
            catch_area_union(out, &has, tx - 8, ty - 8, tx + 8, ty + 8);
        }
    }
    return has;
}

static bool catch_particles_bounds(const chick_catch_t *c, lv_area_t *out)
{
    bool has = false;
    for (uint8_t i = 0; i < c->particle_count; ++i) {
        const chick_catch_particle_t *p = &c->particles[i];
        int r = (int)p->size + (p->star ? 5 : 2);
        catch_area_union(out, &has, (int)p->x - r, (int)p->y - r, (int)p->x + r, (int)p->y + r);
    }
    return has;
}

static bool catch_badge_bounds(const chick_catch_t *c, const chick_fsm_t *f, lv_area_t *out)
{
    bool has = false;
    if (c->badge_ms && c->combo > 0 && f) {
        float scale = chick_pose_scale(f);
        int cx = (int)f->pet_x;
        int cy = (int)f->ground_y - (int)(192.0f * scale);
        if (cy < 216) cy = 216;
        if (cx < 92) cx = 92;
        if (cx > 318) cx = 318;
        const int total_w = (CHICK_CATCH_MAX_COMBO - 1u) * 14 + 8;
        int x0 = cx - total_w / 2;
        catch_area_union(out, &has, x0 - 9, cy - 9, x0 + total_w + 9, cy + 10);
    }
    return has;
}

static void catch_invalidate_pair(lv_obj_t *layer, bool had, const lv_area_t *prev,
                                  bool has, const lv_area_t *cur)
{
    if (had && has) {
        if (cur->x1 <= prev->x2 + 6 && cur->x2 + 6 >= prev->x1 &&
            cur->y1 <= prev->y2 + 6 && cur->y2 + 6 >= prev->y1) {
            lv_area_t u = {
                .x1 = cur->x1 < prev->x1 ? cur->x1 : prev->x1,
                .y1 = cur->y1 < prev->y1 ? cur->y1 : prev->y1,
                .x2 = cur->x2 > prev->x2 ? cur->x2 : prev->x2,
                .y2 = cur->y2 > prev->y2 ? cur->y2 : prev->y2,
            };
            lv_obj_invalidate_area(layer, &u);
        } else {
            lv_obj_invalidate_area(layer, prev);
            lv_obj_invalidate_area(layer, cur);
        }
    } else if (had) {
        lv_obj_invalidate_area(layer, prev);
    } else if (has) {
        lv_obj_invalidate_area(layer, cur);
    }
}

static void catch_box(lv_layer_t *l, int x, int y, int w, int h, int r, uint32_t color, int opa)
{
    if (opa <= 0 || w <= 0 || h <= 0) return;
    if (!catch_hits(&l->_clip_area, x, y, x + w - 1, y + h - 1)) return;
    if (opa > 255) opa = 255;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    d.bg_opa = (lv_opa_t)opa;
    d.radius = r;
    lv_area_t a = { x, y, x + w - 1, y + h - 1 };
    lv_draw_rect(l, &d, &a);
}

static void catch_sparkle(lv_layer_t *l, int x, int y, int arm, uint32_t color, int opa)
{
    if (opa <= 0 || arm <= 0) return;
    catch_box(l, x - arm, y, arm * 2 + 1, 1, 0, color, opa);
    catch_box(l, x, y - arm, 1, arm * 2 + 1, 0, color, opa);
    catch_box(l, x - 1, y - 1, 3, 3, 1, 0xffffff, opa * 220 / 255);
}

static void catch_draw_bee(lv_layer_t *l, const chick_catch_t *c)
{
    int cx = (int)(c->bug_x + 0.5f);
    int cy = (int)(c->bug_y + 0.5f);
    int opa = c->bug_opa;
    float flap = 0.28f + 0.72f * fabsf(sinf(c->wing_phase));
    int ww = (int)(11.0f * flap + 0.5f);
    int wh = (int)(7.0f + 0.5f);
    if (ww < 3) ww = 3;

    /* High-frequency translucent wings */
    catch_box(l, cx - ww - 1, cy - wh - 2, ww, wh, LV_RADIUS_CIRCLE, 0xf4f7ff, opa * 170 / 255);
    catch_box(l, cx + 2,      cy - wh - 2, ww, wh, LV_RADIUS_CIRCLE, 0xf4f7ff, opa * 170 / 255);

    /* Yellow-black striped abdomen: readable at a glance as a risk target */
    catch_box(l, cx - 7, cy - 5, 14, 11, LV_RADIUS_CIRCLE, 0xffd84a, opa);
    catch_box(l, cx - 6, cy - 4, 3, 9, 1, 0x2a2114, opa);
    catch_box(l, cx - 1, cy - 4, 3, 9, 1, 0x2a2114, opa);
    catch_box(l, cx + 4, cy - 4, 3, 9, 1, 0x2a2114, opa);
    catch_box(l, cx - 3, cy - 8, 6, 5, LV_RADIUS_CIRCLE, 0x3a2a16, opa);
    if (c->firefly) {
        catch_box(l, cx - 12, cy - 12, 24, 24, LV_RADIUS_CIRCLE, 0xffe27a, opa * 36 / 255);
    }
}

static void catch_draw_butterfly(lv_layer_t *l, const chick_catch_t *c)
{
    /* Soft illustrated palettes harmonized with the meadow & chick */
    static const uint32_t wing_outer[3] = { 0xffb347, 0xf27ea9, 0x62c8f5 };
    static const uint32_t wing_inner[3] = { 0xffe27a, 0xffbdd4, 0xb8ecff };
    static const uint32_t wing_dot[3]   = { 0xfff8dc, 0xfff2f7, 0xf2fbff };
    uint32_t out_c = wing_outer[c->color_idx % 3u];
    uint32_t in_c  = wing_inner[c->color_idx % 3u];
    uint32_t dot_c = wing_dot[c->color_idx % 3u];
    if (c->bug_kind == BUG_GOLDEN) {
        out_c = 0xffc43a;
        in_c = 0xfff1a0;
        dot_c = 0xffffff;
    }

    int cx = (int)(c->bug_x + 0.5f);
    int cy = (int)(c->bug_y + 0.5f);
    int opa = c->bug_opa;
    /* Smooth 3/4 flutter silhouette: wings fold inward and lift slightly as they beat. */
    float flap = 0.36f + 0.64f * fabsf(sinf(c->wing_phase));
    float lift = sinf(c->wing_phase * 2.0f) * 1.8f;
    float boost = (c->in_sweet_spot && c->phase == CHICK_CATCH_FLYING) ? 1.12f : 1.0f;
    if (c->bug_kind == BUG_GOLDEN) boost *= 1.08f;

    int uw = (int)(13.0f * flap * boost + 0.5f);
    int uh = (int)(11.0f * boost + 0.5f);
    int lw = (int)(9.0f * flap * boost + 0.5f);
    int lh = (int)(8.0f * boost + 0.5f);
    if (uw < 4) uw = 4;
    if (lw < 3) lw = 3;
    int uy = cy - uh + (int)lift;

    /* Upper wings: rounded outer petal + soft warm inner lobe + highlight dot */
    catch_box(l, cx - uw - 1, uy, uw, uh, LV_RADIUS_CIRCLE, out_c, opa);
    catch_box(l, cx + 2,      uy, uw, uh, LV_RADIUS_CIRCLE, out_c, opa);
    if (uw >= 6) {
        catch_box(l, cx - uw + 1, uy + 1, uw - 2, uh - 3, LV_RADIUS_CIRCLE, in_c, opa * 230 / 255);
        catch_box(l, cx + 3,      uy + 1, uw - 2, uh - 3, LV_RADIUS_CIRCLE, in_c, opa * 230 / 255);
        catch_box(l, cx - uw / 2 - 2, uy + 2, 3, 3, LV_RADIUS_CIRCLE, dot_c, opa * 220 / 255);
        catch_box(l, cx + uw / 2,     uy + 2, 3, 3, LV_RADIUS_CIRCLE, dot_c, opa * 220 / 255);
    }

    /* Lower wings: smaller overlapping petals */
    catch_box(l, cx - lw,     cy - 1, lw, lh, LV_RADIUS_CIRCLE, out_c, opa * 235 / 255);
    catch_box(l, cx + 1,      cy - 1, lw, lh, LV_RADIUS_CIRCLE, out_c, opa * 235 / 255);
    if (lw >= 5) {
        catch_box(l, cx - lw + 2, cy,     lw - 3, lh - 2, LV_RADIUS_CIRCLE, in_c, opa * 210 / 255);
        catch_box(l, cx + 2,      cy,     lw - 3, lh - 2, LV_RADIUS_CIRCLE, in_c, opa * 210 / 255);
    }

    /* Delicate antennae */
    lv_draw_line_dsc_t ant;
    lv_draw_line_dsc_init(&ant);
    ant.color = lv_color_hex(0x6b472c);
    ant.width = 1;
    ant.opa = (lv_opa_t)(opa * 200 / 255);
    ant.p1 = (lv_point_precise_t){ cx, cy - 5 };
    ant.p2 = (lv_point_precise_t){ cx - 4, cy - 10 };
    lv_draw_line(l, &ant);
    ant.p2 = (lv_point_precise_t){ cx + 4, cy - 10 };
    lv_draw_line(l, &ant);

    /* Slender tapered body + head */
    catch_box(l, cx - 1, cy - 6, 3, 3, LV_RADIUS_CIRCLE, 0x5c3c24, opa);
    catch_box(l, cx - 1, cy - 4, 3, 10, LV_RADIUS_CIRCLE, 0x6e4a2e, opa);

    /* Crisp twinkling sparkles instead of a flat disc when entering the sweet spot */
    if (c->in_sweet_spot && c->phase == CHICK_CATCH_FLYING) {
        int tw = (int)(170.0f + 85.0f * sinf(c->wing_phase * 0.7f));
        catch_sparkle(l, cx - uw - 5, uy - 2, 3, 0xfff7b8, opa * tw / 255);
        catch_sparkle(l, cx + uw + 5, cy + 4, 2, 0xffffff, opa * (255 - tw / 3) / 255);
    }
}

static void catch_draw_firefly(lv_layer_t *l, const chick_catch_t *c)
{
    int cx = (int)(c->bug_x + 0.5f);
    int cy = (int)(c->bug_y + 0.5f);
    float pulse = 0.65f + 0.35f * sinf(c->wing_phase);
    float boost = c->in_sweet_spot ? 1.22f : 1.0f;
    if (c->bug_kind == BUG_GOLDEN) boost *= 1.12f;
    int opa = (int)((float)c->bug_opa * pulse);

    int r_outer = (int)(16.0f * boost);
    int r_mid   = (int)(9.0f * boost);
    int r_core  = c->in_sweet_spot ? 4 : 3;

    /* Soft 2-dot trailing glow opposite to flight velocity */
    for (int t = 1; t <= 2; ++t) {
        int tx = cx - (int)(c->bug_vx * 0.055f * (float)t);
        int ty = cy - (int)(c->bug_vy * 0.055f * (float)t);
        int tr = 4 - t;
        catch_box(l, tx - tr, ty - tr, tr * 2, tr * 2, LV_RADIUS_CIRCLE, 0xc8ff78, opa * (58 - t * 22) / 255);
    }

    catch_box(l, cx - r_outer, cy - r_outer, r_outer * 2, r_outer * 2, LV_RADIUS_CIRCLE, 0xb8ff66, opa * 42 / 255);
    catch_box(l, cx - r_mid,   cy - r_mid,   r_mid * 2,   r_mid * 2,   LV_RADIUS_CIRCLE, 0xe4ff7a, opa * 130 / 255);
    catch_box(l, cx - r_core,  cy - r_core,  r_core * 2,  r_core * 2,  LV_RADIUS_CIRCLE, 0xffffe6, c->bug_opa);
    if (c->in_sweet_spot && c->phase == CHICK_CATCH_FLYING) {
        catch_sparkle(l, cx + 10, cy - 8, 2, 0xf2ffae, opa * 210 / 255);
    }
}

static void catch_draw_badge(lv_layer_t *l, const chick_catch_t *c, const chick_fsm_t *f)
{
    if (!c->badge_ms || c->combo == 0 || !f) return;
    int opa = c->badge_ms < 320u ? (int)(c->badge_ms * 255u / 320u) : 255;
    float scale = chick_pose_scale(f);
    int cx = (int)f->pet_x;
    int cy = (int)f->ground_y - (int)(192.0f * scale);
    if (cy < 216) cy = 216;
    if (cx < 92) cx = 92;
    if (cx > 318) cx = 318;

    /* Minimal 5-pip star bar: lit pips show current combo, no font dependency. */
    const int step = 14;
    const int total_w = (CHICK_CATCH_MAX_COMBO - 1u) * step + 8;
    int x0 = cx - total_w / 2;
    catch_box(l, x0 - 7, cy - 7, total_w + 14, 15, 8, 0x1b2238, opa * 110 / 255);
    for (uint8_t i = 0; i < CHICK_CATCH_MAX_COMBO; ++i) {
        int px = x0 + (int)i * step;
        bool lit = i < c->combo;
        uint32_t col = lit ? (c->firefly ? 0xd9ff70 : 0xffdc52) : 0x8a95ad;
        int sz = lit ? 8 : 6;
        int off = lit ? 0 : 1;
        catch_box(l, px + off, cy - 4 + off, sz, sz, LV_RADIUS_CIRCLE, col, lit ? opa : opa * 120 / 255);
    }
}

static void catch_view_draw_cb(lv_event_t *e)
{
    chick_catch_view_t *v = (chick_catch_view_t *)lv_event_get_user_data(e);
    if (!v || !v->catch_rt) return;
    const chick_catch_t *c = v->catch_rt;
    if (!chick_catch_is_visible(c)) return;
    lv_layer_t *l = lv_event_get_layer(e);
    const lv_area_t *clip = &l->_clip_area;

    if (c->bug_visible && c->bug_opa > 0) {
        lv_area_t bb;
        if (catch_bug_bounds(c, &bb) && catch_hits(clip, bb.x1, bb.y1, bb.x2, bb.y2)) {
            if (c->bug_kind == BUG_BEE) catch_draw_bee(l, c);
            else if (c->firefly) catch_draw_firefly(l, c);
            else catch_draw_butterfly(l, c);
        }
    }

    for (uint8_t i = 0; i < c->particle_count; ++i) {
        const chick_catch_particle_t *p = &c->particles[i];
        int opa = 255 - (int)((uint32_t)p->age_ms * 255u / (p->life_ms ? p->life_ms : 1u));
        int sz = p->size;
        if (p->star) catch_sparkle(l, (int)p->x, (int)p->y, sz, p->color, opa);
        else catch_box(l, (int)p->x - sz / 2, (int)p->y - sz / 2, sz, sz, LV_RADIUS_CIRCLE, p->color, opa);
    }

    if (c->badge_ms && c->combo > 0 && v->fsm) {
        lv_area_t bd;
        if (catch_badge_bounds(c, v->fsm, &bd) && catch_hits(clip, bd.x1, bd.y1, bd.x2, bd.y2)) {
            catch_draw_badge(l, c, v->fsm);
        }
    }
}

static inline void chick_catch_view_init(chick_catch_view_t *v, lv_obj_t *parent,
                                         const chick_catch_t *rt, const chick_fsm_t *fsm)
{
    v->catch_rt = rt;
    v->fsm = fsm;
    v->has_bug = false;
    v->has_part = false;
    v->has_badge = false;
    v->has_dirty = false;
    v->badge_combo = 0;
    v->badge_firefly = false;
    v->badge_fading = false;
    /* Keep the transparent overlay permanently non-hidden so spawning/ending never calls
     * lv_obj_set_hidden() on a 410x502 object (which triggers a full-screen invalidation).
     * When idle, catch_view_draw_cb returns immediately on !chick_catch_is_visible(c). */
    v->layer = lv_obj_create(parent);
    lv_obj_remove_style_all(v->layer);
    lv_obj_set_size(v->layer, 410, 502);
    lv_obj_set_pos(v->layer, 0, 0);
    lv_obj_set_clickable(v->layer, false);
    lv_obj_set_scrollable(v->layer, false);
    lv_obj_add_event_cb(v->layer, catch_view_draw_cb, LV_EVENT_DRAW_MAIN, v);
}

static inline void chick_catch_view_sync(chick_catch_view_t *v)
{
    if (!v || !v->layer || !v->catch_rt) return;
    const chick_catch_t *c = v->catch_rt;
    if (!chick_catch_is_visible(c)) {
        if (v->has_bug) lv_obj_invalidate_area(v->layer, &v->bug_prev);
        if (v->has_part) lv_obj_invalidate_area(v->layer, &v->part_prev);
        if (v->has_badge) lv_obj_invalidate_area(v->layer, &v->badge_prev);
        v->has_bug = false;
        v->has_part = false;
        v->has_badge = false;
        v->has_dirty = false;
        return;
    }

    lv_area_t bug_cur = {0, 0, 0, 0};
    bool has_bug_cur = catch_bug_bounds(c, &bug_cur);
    catch_invalidate_pair(v->layer, v->has_bug, &v->bug_prev, has_bug_cur, &bug_cur);
    v->bug_prev = bug_cur;
    v->has_bug = has_bug_cur;

    lv_area_t part_cur = {0, 0, 0, 0};
    bool has_part_cur = catch_particles_bounds(c, &part_cur);
    catch_invalidate_pair(v->layer, v->has_part, &v->part_prev, has_part_cur, &part_cur);
    v->part_prev = part_cur;
    v->has_part = has_part_cur;

    lv_area_t badge_cur = {0, 0, 0, 0};
    bool has_badge_cur = catch_badge_bounds(c, v->fsm, &badge_cur);
    bool fading = has_badge_cur && (c->badge_ms < 320u);
    bool badge_same = v->has_badge && has_badge_cur && !fading && !v->badge_fading &&
                      v->badge_combo == c->combo && v->badge_firefly == c->firefly &&
                      v->badge_prev.x1 == badge_cur.x1 && v->badge_prev.y1 == badge_cur.y1 &&
                      v->badge_prev.x2 == badge_cur.x2 && v->badge_prev.y2 == badge_cur.y2;
    if (!badge_same) {
        catch_invalidate_pair(v->layer, v->has_badge, &v->badge_prev, has_badge_cur, &badge_cur);
    }
    v->badge_prev = badge_cur;
    v->has_badge = has_badge_cur;
    v->badge_combo = c->combo;
    v->badge_firefly = c->firefly;
    v->badge_fading = fading;
    v->has_dirty = v->has_bug || v->has_part || v->has_badge;
}
