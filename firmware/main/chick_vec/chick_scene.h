#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "pet.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Creates the vector chick (and the night coop background image) on the pet screen.
 * Layer order expected by the caller (pet.c):
 *   meadow base + clouds  ->  coop image (night)  ->  chick  ->  foreground grass/flowers  ->  home clock.
 * night_bg_anchor: object the coop image is inserted before? No: the coop image is created here
 * right after the background, so call this BEFORE creating foreground layers. */
void chick_scene_create(lv_obj_t *parent);

/* Called by pet.c after foreground creation so the foreground can be hidden at night.
 * fg objects are passed in. */
void chick_scene_bind_foreground(lv_obj_t *const *clouds, unsigned cloud_count,
                                 lv_obj_t *const *plants, unsigned plant_count,
                                 void (*pause_meadow)(bool));

void chick_scene_set_paused(bool paused);
#ifndef ESP_PLATFORM
void chick_scene_preview_activity(unsigned action);
void chick_scene_preview_peck(void);
void chick_scene_preview_catch(void);
void chick_scene_preview_toggle_coop(void);
void chick_scene_preview_hungry(void);
void chick_scene_preview_cycle_season(void);
void chick_scene_preview_cycle_outfit(void);
#endif
void chick_scene_get_wardrobe(uint8_t *fur, uint8_t *hat, uint8_t *neck);
void chick_scene_set_wardrobe(uint8_t fur, uint8_t hat, uint8_t neck);
typedef struct {
    bool ready;
    bool night;
    bool paused;
    uint8_t fsm_state;
    uint8_t sleep_phase;
    uint8_t weather;
    bool catch_active;
    bool catch_firefly;
    int16_t pet_x;
    int16_t ground_y;
    int16_t hit_x1, hit_y1, hit_x2, hit_y2;
    uint32_t pack_bytes;
    uint32_t uptime_ms;
} chick_scene_diag_t;

void chick_scene_force_sleep(void);
void chick_scene_force_wake(void);
pet_sleep_phase_t chick_scene_sleep_phase(void);
bool chick_scene_ready(void);
bool chick_scene_get_diag(chick_scene_diag_t *out);

#ifdef __cplusplus
}
#endif
