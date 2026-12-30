#pragma once

/* Internal state shared between chick_scene.c and chick_scene_coop.c. */
#include "chick_scene.h"
#include "chick_bg.h"
#include "chick_player.h"
#include "chick_touch.h"
#include "chick_fsm.h"
#include "chick_turn.h"
#include "chick_sky.h"
#include "chick_catch.h"
#include "chick_catch_view.h"
#include "chick_feed.h"
#include "chick_feed_view.h"
#include "chick_store.h"
#include "chick_wardrobe.h"
#include "watch_power.h"

typedef struct {
    chick_pack_t pack;
    chick_player_t player;
    chick_touch_t touch;
    chick_fsm_t fsm;
    chick_view_t view;
    chick_turn_t turn;
    chick_sky_t sky;
    chick_catch_t catch_rt;
    chick_catch_view_t catch_view;
    chick_feed_t feed;
    chick_feed_view_t feed_view;
    chick_store_t store;
    chick_bg_t bg;
    chick_wd_pack_t wd_pack;
    chick_wd_view_t wd_view;
    int fade_ms;
    lv_opa_t fade_opa;
    uint32_t fade_color;
    int coop_fade_ms;
    int8_t coop_fade_dir;     /* 0 idle, +1 fading to cover, -1 fading out */
    uint8_t coop_pending;     /* 0 none, 1 enter, 2 enter+hungry, 3 leave, 4 leave+forage */

    lv_obj_t *parent;
    lv_obj_t *grain;
    bool grain_visible;
    int16_t grain_x, grain_y;
    chick_season_t season;
    uint32_t last_step_poll_ms;

    lv_timer_t *timer;
    bool pressed;
    int16_t px, py;
    uint32_t last_tick_ms;
    bool paused;
    uint32_t paused_at;
    int night;            /* -1 unknown, 0 day, 1 night */
    bool ready;
    uint32_t pack_bytes;
    uint8_t last_weather;
    watch_power_client_t cpu;
} chick_scene_rt_t;

extern chick_scene_rt_t g_chick_scene;

bool chick_scene_cpu_acquire(void);
void chick_scene_cpu_release(bool held);
void chick_scene_apply_background(bool night);
void chick_scene_sync_grain(void);
void chick_scene_apply_pending_anim(void);
void chick_scene_play_direct_clip(chick_clip_id_t clip, uint16_t seg, float speed, bool loop);
void chick_scene_sync_view(int16_t pet_x, int16_t ground_y, float scale);

void chick_coop_enter(uint32_t now);
void chick_coop_leave(uint32_t now, bool forage_after);
void chick_coop_request_enter(uint32_t now, bool hungry);
void chick_coop_request_leave(uint32_t now, bool forage_after);
bool chick_coop_update_fade(uint32_t dt, uint32_t now, bool snap);
void chick_coop_handle_touch(const chick_gesture_event_t *gev, uint32_t now);
void chick_coop_tick(uint32_t dt, uint32_t now);
void chick_coop_poll_step_rewards(uint32_t now);
