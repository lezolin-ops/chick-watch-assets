#include "chick_wardrobe.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
static void *wd_alloc(size_t sz) { return heap_caps_malloc(sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
#else
static void *wd_alloc(size_t sz) { return malloc(sz); }
#endif

static const chick_wd_pack_t *s_global_pack = NULL;

const chick_wd_pack_t *chick_wd_global_pack(void) { return s_global_pack; }
void chick_wd_set_global_pack(const chick_wd_pack_t *pack) { s_global_pack = pack; }

bool chick_wd_pack_init(chick_wd_pack_t *pack, const uint8_t *data, size_t size)
{
    if (!pack || !data || size < sizeof(chick_wd_header_t)) return false;
    const chick_wd_header_t *hdr = (const chick_wd_header_t *)data;
    if (hdr->magic != CHICK_WD_MAGIC || hdr->version != CHICK_WD_VERSION) return false;
    if (hdr->total_size > size || hdr->anchors_offset > size) return false;
    size_t spr_end = sizeof(chick_wd_header_t) + (size_t)hdr->sprite_count * sizeof(chick_wd_sprite_meta_t);
    size_t anc_end = (size_t)hdr->anchors_offset + (size_t)hdr->clip_count * sizeof(chick_wd_clip_anc_t);
    if (spr_end > size || anc_end > size) return false;

    pack->base = data;
    pack->size = size;
    pack->hdr = hdr;
    pack->sprites = (const chick_wd_sprite_meta_t *)(data + sizeof(chick_wd_header_t));
    pack->clips = (const chick_wd_clip_anc_t *)(data + hdr->anchors_offset);
    return true;
}

const chick_wd_sprite_meta_t *chick_wd_get_sprite(const chick_wd_pack_t *pack, uint16_t idx)
{
    if (!pack || !pack->hdr || idx >= pack->hdr->sprite_count) return NULL;
    return &pack->sprites[idx];
}

static void mirror_rgb565a8_inplace(uint8_t *buf, uint16_t w, uint16_t h)
{
    uint8_t *col = buf;
    uint8_t *alp = buf + (size_t)w * (size_t)h * 2u;
    for (uint16_t y = 0; y < h; ++y) {
        uint8_t *cr = col + (size_t)y * w * 2u;
        uint8_t *ar = alp + (size_t)y * w;
        for (uint16_t x = 0; x < w / 2u; ++x) {
            uint16_t rx = (uint16_t)(w - 1u - x);
            uint8_t c0 = cr[x * 2u], c1 = cr[x * 2u + 1u];
            cr[x * 2u] = cr[rx * 2u]; cr[x * 2u + 1u] = cr[rx * 2u + 1u];
            cr[rx * 2u] = c0; cr[rx * 2u + 1u] = c1;
            uint8_t a = ar[x]; ar[x] = ar[rx]; ar[rx] = a;
        }
    }
}

bool chick_wd_decode_sprite(const chick_wd_pack_t *pack, uint16_t idx,
                            uint8_t *dst_buf, size_t dst_cap, bool mirror_x,
                            lv_image_dsc_t *out_dsc)
{
    const chick_wd_sprite_meta_t *m = chick_wd_get_sprite(pack, idx);
    if (!m || !dst_buf || m->raw_size > dst_cap) return false;
    if ((size_t)m->data_offset + (size_t)m->data_size > pack->size) return false;
    if (!chick_inflate_raw(pack->base + m->data_offset, m->data_size, dst_buf, m->raw_size)) {
        return false;
    }
    if (mirror_x) mirror_rgb565a8_inplace(dst_buf, m->w, m->h);
    if (out_dsc) {
        memset(out_dsc, 0, sizeof(*out_dsc));
        out_dsc->header.magic = LV_IMAGE_HEADER_MAGIC;
        out_dsc->header.cf = LV_COLOR_FORMAT_RGB565A8;
        out_dsc->header.w = m->w;
        out_dsc->header.h = m->h;
        out_dsc->header.stride = (uint32_t)m->w * 2u;
        out_dsc->data_size = m->raw_size;
        out_dsc->data = dst_buf;
    }
    return true;
}

bool chick_wd_get_anchor(const chick_wd_pack_t *pack, chick_clip_id_t clip_id,
                         uint16_t frame_idx, chick_wd_anchor_t *out_anc, uint16_t *out_flags)
{
    if (!pack || !pack->hdr || (uint16_t)clip_id >= pack->hdr->clip_count) return false;
    const chick_wd_clip_anc_t *ca = &pack->clips[(uint16_t)clip_id];
    if (out_flags) *out_flags = ca->flags;
    if (ca->frame_count == 0) return false;
    uint16_t fi = (uint16_t)(frame_idx % ca->frame_count);
    size_t off = (size_t)ca->data_offset + (size_t)fi * sizeof(chick_wd_anchor_t);
    if (off + sizeof(chick_wd_anchor_t) > pack->size) return false;
    chick_wd_anchor_t tmp;
    memcpy(&tmp, pack->base + off, sizeof(tmp));
    if (out_anc) *out_anc = tmp;
    if (out_flags) *out_flags = (uint16_t)(ca->flags | tmp.flags);
    return true;
}

void chick_wd_remap_palette(const uint8_t *src_pal, uint16_t count,
                            uint8_t fur_id, uint8_t *dst_pal)
{
    if (!src_pal || !dst_pal) return;
    if (fur_id == CHICK_FUR_YELLOW || fur_id >= CHICK_FUR_COUNT) {
        memcpy(dst_pal, src_pal, (size_t)count * 3u);
        return;
    }
    /* Smooth HSV hue-ramp + warm shading targets matching verified concept art */
    float tr = 255.0f, tg = 198.0f, tb = 214.0f;
    float sr = 228.0f, sg = 152.0f, sb = 174.0f;
    if (fur_id == CHICK_FUR_CREAM) {
        tr = 253.0f; tg = 248.0f; tb = 236.0f;
        sr = 222.0f; sg = 206.0f; sb = 184.0f;
    }

    for (uint16_t i = 0; i < count; ++i) {
        uint16_t c565 = (uint16_t)src_pal[i * 3u] | ((uint16_t)src_pal[i * 3u + 1u] << 8);
        uint8_t a = src_pal[i * 3u + 2u];
        dst_pal[i * 3u + 2u] = a;
        if (a < 8u) {
            dst_pal[i * 3u] = src_pal[i * 3u];
            dst_pal[i * 3u + 1u] = src_pal[i * 3u + 1u];
            continue;
        }
        float r = (float)(((c565 >> 11) & 31u) * 255u / 31u);
        float g = (float)(((c565 >> 5) & 63u) * 255u / 63u);
        float b = (float)((c565 & 31u) * 255u / 31u);
        float mx = fmaxf(r, fmaxf(g, b));
        float mn = fminf(r, fminf(g, b));
        float d = mx - mn;
        float sat = mx > 1.0f ? d / mx : 0.0f;
        float h = 0.0f;
        if (d > 0.5f) {
            if (mx == r) h = 60.0f * fmodf((g - b) / d + 6.0f, 6.0f);
            else if (mx == g) h = 60.0f * ((b - r) / d + 2.0f);
            else h = 60.0f * ((r - g) / d + 4.0f);
        }
        float hw = 0.0f;
        if (h >= 34.0f && h <= 68.0f) {
            float wlo = fminf(1.0f, fmaxf(0.0f, (h - 34.0f) / 9.0f));
            float whi = fminf(1.0f, fmaxf(0.0f, (68.0f - h) / 8.0f));
            hw = wlo * whi;
        }
        float vw = fminf(1.0f, fmaxf(0.0f, (mx - 110.0f) / 50.0f));
        float sw = fminf(1.0f, fmaxf(0.0f, (sat - 0.20f) / 0.22f));
        float w = hw * vw * sw;
        if (w > 0.001f) {
            float lum = (0.299f * r + 0.587f * g + 0.114f * b) / 212.0f;
            float sh = fmaxf(0.0f, fminf(1.0f, (lum - 0.72f) / 0.30f));
            float gain = fminf(1.08f, lum / 0.96f);
            float nr = r * (1.0f - w) + (sr * (1.0f - sh) + tr * sh) * gain * w;
            float ng = g * (1.0f - w) + (sg * (1.0f - sh) + tg * sh) * gain * w;
            float nb = b * (1.0f - w) + (sb * (1.0f - sh) + tb * sh) * gain * w;
            uint32_t ri = (uint32_t)fminf(255.0f, fmaxf(0.0f, nr + 0.5f));
            uint32_t gi = (uint32_t)fminf(255.0f, fmaxf(0.0f, ng + 0.5f));
            uint32_t bi = (uint32_t)fminf(255.0f, fmaxf(0.0f, nb + 0.5f));
            c565 = (uint16_t)(((ri >> 3) << 11) | ((gi >> 2) << 5) | (bi >> 3));
        }
        dst_pal[i * 3u] = (uint8_t)(c565 & 0xFFu);
        dst_pal[i * 3u + 1u] = (uint8_t)((c565 >> 8) & 0xFFu);
    }
}

bool chick_wd_decode_icon(uint8_t slot, uint8_t item_id,
                          uint8_t *dst_buf, size_t dst_cap, lv_image_dsc_t *out_dsc)
{
    if (!s_global_pack || item_id < 1u || item_id > 4u || slot > 1u) return false;
    uint16_t idx = (uint16_t)(16u + slot * 4u + (item_id - 1u));
    return chick_wd_decode_sprite(s_global_pack, idx, dst_buf, dst_cap, false, out_dsc);
}

void chick_wd_view_init(chick_wd_view_t *v, const chick_wd_pack_t *pack, lv_obj_t *parent)
{
    if (!v) return;
    memset(v, 0, sizeof(*v));
    v->pack = pack;
    v->loaded_neck = -1;
    v->loaded_hat = -1;
    v->pal_clip = -1;
    if (!parent) return;

    v->neck_img = lv_image_create(parent);
    lv_obj_set_clickable(v->neck_img, false);
    lv_obj_set_scrollable(v->neck_img, false);
    lv_obj_set_hidden(v->neck_img, true);

    v->hat_img = lv_image_create(parent);
    lv_obj_set_clickable(v->hat_img, false);
    lv_obj_set_scrollable(v->hat_img, false);
    lv_obj_set_hidden(v->hat_img, true);
}

static void place_overlay(lv_obj_t *img, const chick_wd_sprite_meta_t *m,
                          int16_t pet_x, int16_t ground_y, float depth_scale,
                          float anc_x, float anc_y, float rot_deg, bool mirror_x)
{
    /* Compute sprite center in chick local canvas (248x279, ground pivot (124, 255)),
     * then transform into screen coords using the exact same depth_scale as chick_view_sync! */
    float dx = (float)m->dx_10 * 0.1f * (mirror_x ? -1.0f : 1.0f);
    float dy = (float)m->dy_10 * 0.1f;
    float rad = rot_deg * (3.14159265f / 180.0f);
    float cs = cosf(rad), sn = sinf(rad);
    float rdx = dx * cs - dy * sn;
    float rdy = dx * sn + dy * cs;

    float local_cx = anc_x + rdx;
    float local_cy = anc_y + rdy;
    float scr_cx = (float)pet_x + (local_cx - (float)(CHICK_SRC_CANVAS_W / 2)) * depth_scale;
    float scr_cy = (float)ground_y + (local_cy - (float)CHICK_SRC_GROUND_Y) * depth_scale;

    int32_t sx = (int32_t)lroundf(scr_cx - (float)m->w * 0.5f);
    int32_t sy = (int32_t)lroundf(scr_cy - (float)m->h * 0.5f);
    uint32_t lv_scale = (uint32_t)(depth_scale * LV_SCALE_NONE + 0.5f);
    int32_t lv_rot = (int32_t)lroundf(rot_deg * 10.0f);

    lv_image_set_pivot(img, m->w / 2, m->h / 2);
    lv_image_set_scale(img, lv_scale);
    lv_image_set_rotation(img, lv_rot);
    lv_obj_set_pos(img, sx, sy);
    if (lv_obj_is_hidden(img)) lv_obj_set_hidden(img, false);
}

void chick_wd_view_hide(chick_wd_view_t *v)
{
    if (!v) return;
    if (v->neck_img && !lv_obj_is_hidden(v->neck_img)) lv_obj_set_hidden(v->neck_img, true);
    if (v->hat_img && !lv_obj_is_hidden(v->hat_img)) lv_obj_set_hidden(v->hat_img, true);
    v->neck_visible = false;
    v->hat_visible = false;
}

void chick_wd_view_sync(chick_wd_view_t *v, chick_player_t *pl,
                        int16_t pet_x, int16_t ground_y, float scale,
                        uint8_t fur_id, uint8_t hat_id, uint8_t neck_id)
{
    if (!v || !pl || !pl->pack) return;

    /* 1) Palette fur recolor: O(128) only when fur or clip changes. */
    if (fur_id == CHICK_FUR_YELLOW || fur_id >= CHICK_FUR_COUNT) {
        if (pl->pal_override != NULL) {
            pl->pal_override = NULL;
            v->pal_fur = CHICK_FUR_YELLOW;
            v->pal_clip = -1;
            chick_player_decode_frame(pl, pl->current_frame);
        }
    } else if (v->pal_fur != fur_id || v->pal_clip != (int16_t)pl->clip_id) {
        const chick_clip_meta_t *clip = chick_pack_get_clip(pl->pack, pl->clip_id);
        if (clip && clip->palette_count <= CHICK_ASSET_PALETTE_MAX) {
            chick_wd_remap_palette(pl->pack->base + clip->palette_offset,
                                   clip->palette_count, fur_id, v->pal_buf);
            pl->pal_override = v->pal_buf;
            v->pal_fur = fur_id;
            v->pal_clip = (int16_t)pl->clip_id;
            chick_player_decode_frame(pl, pl->current_frame);
        }
    }

    /* 2) Worn overlays: zero overhead when both slots are empty. */
    if (!v->pack || (!hat_id && !neck_id)) {
        chick_wd_view_hide(v);
        return;
    }

    chick_wd_anchor_t anc;
    uint16_t cflags = 0;
    if (!chick_wd_get_anchor(v->pack, pl->clip_id, pl->current_frame, &anc, &cflags) ||
        (cflags & 4u)) {
        chick_wd_view_hide(v);
        return;
    }

    /* Lazy-allocate reusable PSRAM sprite buffers on first equip. */
    if (!v->buf_cap && v->pack->hdr->max_sprite_bytes > 0) {
        size_t cap = v->pack->hdr->max_sprite_bytes;
        v->neck_buf = (uint8_t *)wd_alloc(cap);
        v->hat_buf = (uint8_t *)wd_alloc(cap);
        if (v->neck_buf && v->hat_buf) v->buf_cap = cap;
    }
    if (!v->buf_cap) {
        chick_wd_view_hide(v);
        return;
    }

    bool is_side = (cflags & 1u) != 0;
    bool mirror_x = (cflags & 2u) != 0;
    float rot_deg = (float)anc.rot_10 * 0.1f;

    if (neck_id >= 1u && neck_id < CHICK_NECK_COUNT && v->neck_img) {
        int16_t key = (int16_t)(((int)neck_id << 2) | (is_side ? 2 : 0) | (mirror_x ? 1 : 0));
        uint16_t spr_idx = (uint16_t)((is_side ? 12u : 4u) + (neck_id - 1u));
        const chick_wd_sprite_meta_t *m = chick_wd_get_sprite(v->pack, spr_idx);
        if (m) {
            if (v->loaded_neck != key) {
                if (chick_wd_decode_sprite(v->pack, spr_idx, v->neck_buf, v->buf_cap, mirror_x, &v->neck_dsc)) {
                    lv_image_set_src(v->neck_img, &v->neck_dsc);
                    v->loaded_neck = key;
                }
            }
            if (v->loaded_neck == key) {
                place_overlay(v->neck_img, m, pet_x, ground_y, scale,
                              (float)anc.bx_10 * 0.1f, (float)anc.by_10 * 0.1f,
                              rot_deg * 0.40f, mirror_x);
                v->neck_visible = true;
            }
        }
    } else if (v->neck_img && !lv_obj_is_hidden(v->neck_img)) {
        lv_obj_set_hidden(v->neck_img, true);
        v->neck_visible = false;
    }

    if (hat_id >= 1u && hat_id < CHICK_HAT_COUNT && v->hat_img) {
        int16_t key = (int16_t)(((int)hat_id << 2) | (is_side ? 2 : 0) | (mirror_x ? 1 : 0));
        uint16_t spr_idx = (uint16_t)((is_side ? 8u : 0u) + (hat_id - 1u));
        const chick_wd_sprite_meta_t *m = chick_wd_get_sprite(v->pack, spr_idx);
        if (m) {
            if (v->loaded_hat != key) {
                if (chick_wd_decode_sprite(v->pack, spr_idx, v->hat_buf, v->buf_cap, mirror_x, &v->hat_dsc)) {
                    lv_image_set_src(v->hat_img, &v->hat_dsc);
                    v->loaded_hat = key;
                }
            }
            if (v->loaded_hat == key) {
                place_overlay(v->hat_img, m, pet_x, ground_y, scale,
                              (float)anc.ex_10 * 0.1f, (float)anc.ey_10 * 0.1f,
                              rot_deg, mirror_x);
                v->hat_visible = true;
            }
        }
    } else if (v->hat_img && !lv_obj_is_hidden(v->hat_img)) {
        lv_obj_set_hidden(v->hat_img, true);
        v->hat_visible = false;
    }
}

const char *chick_wd_fur_name(uint8_t fur_id)
{
    static const char *k[] = {"原色鹅黄", "樱花粉", "奶白棉花"};
    return fur_id < CHICK_FUR_COUNT ? k[fur_id] : k[0];
}

const char *chick_wd_hat_name(uint8_t hat_id)
{
    static const char *k[] = {"无", "草帽", "蝴蝶结", "墨镜", "针织帽"};
    return hat_id < CHICK_HAT_COUNT ? k[hat_id] : k[0];
}

const char *chick_wd_neck_name(uint8_t neck_id)
{
    static const char *k[] = {"无", "领结", "花边领", "红领巾", "围巾"};
    return neck_id < CHICK_NECK_COUNT ? k[neck_id] : k[0];
}
