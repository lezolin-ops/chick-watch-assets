#pragma once
#include "lvgl.h"
#include "chick_battle.h"
#include "chick_battle_pack.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    lv_obj_t *layer;
    lv_obj_t *image;
    lv_image_dsc_t dsc;
    uint16_t *fb;
    chick_battle_assets_t assets;
    chick_battle_pack_t pack;
    const chick_battle_t *battle;
    uint32_t hud_hash;
    bool bg_drawn;
    bool visible;
} chick_battle_view_t;

bool chick_battle_view_init(chick_battle_view_t *view, lv_obj_t *parent, const uint8_t *blob, size_t blob_len);
void chick_battle_view_bind(chick_battle_view_t *view, const chick_battle_t *battle);
bool chick_battle_view_show(chick_battle_view_t *view);
void chick_battle_view_hide(chick_battle_view_t *view);
void chick_battle_view_draw(chick_battle_view_t *view);
void chick_battle_view_deinit(chick_battle_view_t *view);

#ifdef __cplusplus
}
#endif
