#pragma once
/* v1.3 Chick Wardrobe runtime:
 * - Real-time 128-entry CHIK v3 palette fur recolor (0 KB Flash, O(128) per clip switch)
 * - WDRB v1 binary pack reader (24 raw-deflate RGB565A8 sprites + 1,580 optical-mocap anchors)
 * - Live front/side LVGL overlay view locked to chick depth perspective & head rotation
 * - Shop 64x64 icon decoder for Settings -> "小鸡衣橱" */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "lvgl.h"
#include "chick_pack.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_WD_MAGIC   0x42524457u /* 'WDRB' */
#define CHICK_WD_VERSION 2u

typedef enum {
    CHICK_FUR_YELLOW = 0, /* 原色鹅黄 */
    CHICK_FUR_SAKURA = 1, /* 樱花粉 */
    CHICK_FUR_CREAM  = 2, /* 奶白棉花 */
    CHICK_FUR_COUNT  = 3
} chick_fur_id_t;

typedef enum {
    CHICK_HAT_NONE       = 0,
    CHICK_HAT_STRAW      = 1, /* 田园草帽 */
    CHICK_HAT_BOW_CLIP   = 2, /* 白蝴蝶结 */
    CHICK_HAT_SUNGLASSES = 3, /* 酷盖墨镜 */
    CHICK_HAT_BEANIE     = 4, /* 冬日针织帽 */
    CHICK_HAT_COUNT      = 5
} chick_hat_id_t;

typedef enum {
    CHICK_NECK_NONE        = 0,
    CHICK_NECK_MINT_BOW    = 1, /* 浅绿领结 */
    CHICK_NECK_PINK_COLLAR = 2, /* 粉花边领 */
    CHICK_NECK_RED_BANDANA = 3, /* 红探险巾 */
    CHICK_NECK_PLAID_SCARF = 4, /* 红格围巾 */
    CHICK_NECK_COUNT       = 5
} chick_neck_id_t;

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint16_t version;
    uint16_t sprite_count;
    uint16_t clip_count;
    uint16_t reserved;
    uint32_t max_sprite_bytes;
    uint32_t anchors_offset;
    uint32_t total_size;
} chick_wd_header_t;

typedef struct __attribute__((packed)) {
    uint16_t w;
    uint16_t h;
    int16_t  dx_10;
    int16_t  dy_10;
    uint32_t data_offset;
    uint32_t data_size;
    uint32_t raw_size;
    uint8_t  slot;   /* 0=head, 1=neck, 2=icon */
    uint8_t  flags;  /* bit0=side */
    uint16_t pad;
} chick_wd_sprite_meta_t;

typedef struct __attribute__((packed)) {
    uint32_t data_offset;
    uint16_t frame_count;
    uint16_t flags;  /* bit0=side, bit1=mirror_x, bit2=hide */
} chick_wd_clip_anc_t;

typedef struct __attribute__((packed)) {
    int16_t  ex_10;
    int16_t  ey_10;
    int16_t  rot_10;
    int16_t  bx_10;
    int16_t  by_10;
    uint16_t flags;  /* bit0=side, bit1=mirror_x, bit2=hide */
} chick_wd_anchor_t;

typedef struct {
    const uint8_t *base;
    size_t         size;
    const chick_wd_header_t      *hdr;
    const chick_wd_sprite_meta_t *sprites;
    const chick_wd_clip_anc_t    *clips;
} chick_wd_pack_t;

typedef struct {
    const chick_wd_pack_t *pack;
    lv_obj_t     *neck_img;
    lv_obj_t     *hat_img;
    lv_image_dsc_t neck_dsc;
    lv_image_dsc_t hat_dsc;
    uint8_t      *neck_buf;
    uint8_t      *hat_buf;
    size_t        buf_cap;
    int16_t       loaded_neck;   /* encoded (id<<2)|(side<<1)|mirror, -1=none */
    int16_t       loaded_hat;
    uint8_t       pal_buf[CHICK_ASSET_PALETTE_MAX * 3u];
    uint8_t       pal_fur;
    int16_t       pal_clip;
    bool          neck_visible;
    bool          hat_visible;
} chick_wd_view_t;

bool chick_wd_pack_init(chick_wd_pack_t *pack, const uint8_t *data, size_t size);
const chick_wd_pack_t *chick_wd_global_pack(void);
void chick_wd_set_global_pack(const chick_wd_pack_t *pack);

const chick_wd_sprite_meta_t *chick_wd_get_sprite(const chick_wd_pack_t *pack, uint16_t idx);
bool chick_wd_decode_sprite(const chick_wd_pack_t *pack, uint16_t idx,
                            uint8_t *dst_buf, size_t dst_cap, bool mirror_x,
                            lv_image_dsc_t *out_dsc);
bool chick_wd_get_anchor(const chick_wd_pack_t *pack, chick_clip_id_t clip_id,
                         uint16_t frame_idx, chick_wd_anchor_t *out_anc, uint16_t *out_flags);

/* Remap a CHIK v3 128-entry RGB565+A8 palette to the target fur color in O(count). */
void chick_wd_remap_palette(const uint8_t *src_pal, uint16_t count,
                            uint8_t fur_id, uint8_t *dst_pal);

/* Decode a 64x64 shop icon (slot: 0=hat, 1=neck; item_id: 1..4). */
bool chick_wd_decode_icon(uint8_t slot, uint8_t item_id,
                          uint8_t *dst_buf, size_t dst_cap, lv_image_dsc_t *out_dsc);

void chick_wd_view_init(chick_wd_view_t *v, const chick_wd_pack_t *pack, lv_obj_t *parent);
void chick_wd_view_sync(chick_wd_view_t *v, chick_player_t *pl,
                        int16_t pet_x, int16_t ground_y, float scale,
                        uint8_t fur_id, uint8_t hat_id, uint8_t neck_id);
void chick_wd_view_hide(chick_wd_view_t *v);

const char *chick_wd_fur_name(uint8_t fur_id);
const char *chick_wd_hat_name(uint8_t hat_id);
const char *chick_wd_neck_name(uint8_t neck_id);

#ifdef __cplusplus
}
#endif
