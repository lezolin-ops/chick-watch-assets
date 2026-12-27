#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "chick_pack.h"

#ifdef __cplusplus
extern "C" {
#endif

/* LVGL v9 RGB565A8 view of the decoder's front buffer. */
typedef struct {
    lv_image_dsc_t dsc;
    lv_obj_t *img;
    lv_area_t dirty_prev;
    uint16_t last_w;
    uint16_t last_h;
    bool has_dirty;
} chick_view_t;

void chick_view_init(chick_view_t *v, lv_obj_t *parent);

/* Point the LVGL image at the player's front RGB565A8 buffer and place it on the
 * ground line. Position is even-aligned for the CO5300 QSPI window. */
void chick_view_sync(chick_view_t *v, chick_player_t *pl, int16_t pet_x, int16_t ground_y, float scale);

#ifdef __cplusplus
}
#endif
