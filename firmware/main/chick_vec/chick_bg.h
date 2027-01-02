#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "lvgl.h"
#include "chick_feed.h"
#include "chick_store.h"

typedef enum {
    CHICK_BG_NONE = -1,
    CHICK_BG_SUMMER_LAYERED = 0,
    CHICK_BG_SPRING_SAKURA,
    CHICK_BG_AUTUMN_MAPLE,
    CHICK_BG_WINTER_SNOW,
    CHICK_BG_COOP_DAY,
    CHICK_BG_COOP_NIGHT,
} chick_bg_id_t;

typedef struct {
    lv_obj_t *img;
    lv_image_dsc_t dsc;
    uint8_t *pixels;
    chick_bg_id_t loaded;
    chick_bg_id_t active;
    lv_obj_t *clouds[2];
    unsigned cloud_count;
    lv_obj_t *plants[4];
    unsigned plant_count;
    void (*pause_meadow)(bool);
    bool (*cpu_acquire)(void);
    void (*cpu_release)(bool);
} chick_bg_t;

void chick_bg_init(chick_bg_t *bg, lv_obj_t *parent,
                   bool (*cpu_acquire)(void), void (*cpu_release)(bool));

void chick_bg_bind_foreground(chick_bg_t *bg,
                              lv_obj_t *const *clouds, unsigned cloud_count,
                              lv_obj_t *const *plants, unsigned plant_count,
                              void (*pause_meadow)(bool));

chick_bg_id_t chick_bg_desired(bool night, chick_world_scene_t world, chick_season_t season);

void chick_bg_apply(chick_bg_t *bg, chick_bg_id_t want, bool scene_paused, int ground_y);

void chick_bg_set_meadow_paused(chick_bg_t *bg, bool paused);

/* Bytes currently held in the shared RGB565 decode buffer (0 if released). */
size_t chick_bg_resident_bytes(const chick_bg_t *bg);

/* Drop the decoded full-screen buffer; next CBG1 apply reallocates on demand. */
void chick_bg_release_pixels(chick_bg_t *bg);

#ifndef ESP_PLATFORM
uint8_t *chick_bg_read_host_asset(const char *name, size_t *len);
#endif
