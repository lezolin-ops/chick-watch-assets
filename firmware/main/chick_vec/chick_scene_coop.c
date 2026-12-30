/* Day Coop feeding scene glue and step-milestone food reward persistence. */
#include "chick_scene_priv.h"
#include "watch_audio.h"
#include "watch_clock.h"
#include "watch_steps.h"

#include <time.h>

#ifdef ESP_PLATFORM
#include "esp_log.h"
static const char *TAG = "chick_coop";
#else
#include <stdio.h>
#define ESP_LOGI(tag, ...) do { printf(__VA_ARGS__); puts(""); } while (0)
#endif

static uint32_t current_day_yyyymmdd(void)
{
#ifdef ESP_PLATFORM
    if (!watch_clock_time_valid()) return 0;
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    if (t.tm_year + 1900 < 2025) return 0;
    return (uint32_t)(t.tm_year + 1900) * 10000u + (uint32_t)(t.tm_mon + 1) * 100u + (uint32_t)t.tm_mday;
#else
    return 20261227u;
#endif
}

void chick_coop_enter(uint32_t now)
{
    chick_scene_rt_t *s = &g_chick_scene;
    if (s->night == 1 || s->fsm.forced_sleep) return;
    chick_catch_cancel(&s->catch_rt, now);
    chick_catch_view_sync(&s->catch_view);
    s->fsm.forage = false;
    chick_scene_sync_grain();
    chick_feed_enter_coop_day(&s->feed, now);
    s->feed.food_level = s->store.food_level;
    s->fsm.pet_x = s->feed.pet_x;
    s->fsm.ground_y = 432;
    s->fsm.pet_y = 432.0f;
    chick_scene_apply_background(false);
    chick_scene_play_direct_clip(CHICK_CLIP_IDLE_LIFE, 0, CHICK_IDLE_SPEED, true);
    chick_feed_view_sync(&s->feed_view);
    watch_audio_play(CHICK_SFX_CALL, 0, now ^ s->fsm.rng_state);
}

void chick_coop_leave(uint32_t now, bool forage_after)
{
    chick_scene_rt_t *s = &g_chick_scene;
    if (s->feed.scene != CHICK_WORLD_COOP_DAY) return;
    s->feed.scene = CHICK_WORLD_MEADOW;
    s->feed.phase = CHICK_FEED_IDLE;
    s->feed.grain_count = 0;
    chick_feed_view_sync(&s->feed_view);
    s->fsm.pet_x = (float)CHICK_DEFAULT_X;
    s->fsm.ground_y = CHICK_DEFAULT_GROUND_Y;
    s->fsm.pet_y = (float)CHICK_DEFAULT_GROUND_Y;
    chick_scene_apply_background(s->night == 1);
    if (forage_after && s->night != 1) {
        if (!chick_fsm_peck(&s->fsm, now)) {
            chick_scene_play_direct_clip(CHICK_CLIP_IDLE_LIFE, 0, CHICK_IDLE_SPEED, true);
        } else {
            chick_scene_apply_pending_anim();
        }
    } else {
        chick_scene_play_direct_clip(CHICK_CLIP_IDLE_LIFE, 0, CHICK_IDLE_SPEED, true);
    }
}

void chick_coop_request_enter(uint32_t now, bool hungry)
{
    chick_scene_rt_t *s = &g_chick_scene;
    if (s->night == 1 || s->fsm.forced_sleep || s->feed.scene == CHICK_WORLD_COOP_DAY || s->coop_fade_dir != 0) return;
    if (s->paused || !s->sky.veil || s->fade_ms > 0) {
        chick_coop_enter(now);
        if (hungry) chick_feed_trigger_hungry(&s->feed, now);
        return;
    }
    s->coop_pending = hungry ? 2u : 1u;
    s->coop_fade_dir = 1;
}

void chick_coop_request_leave(uint32_t now, bool forage_after)
{
    chick_scene_rt_t *s = &g_chick_scene;
    if (s->feed.scene != CHICK_WORLD_COOP_DAY || s->coop_fade_dir != 0) return;
    if (s->paused || !s->sky.veil || s->fade_ms > 0) {
        chick_coop_leave(now, forage_after);
        return;
    }
    s->coop_pending = forage_after ? 4u : 3u;
    s->coop_fade_dir = 1;
}

bool chick_coop_update_fade(uint32_t dt, uint32_t now, bool snap)
{
    chick_scene_rt_t *s = &g_chick_scene;
    if (snap) {
        uint8_t pend = s->coop_pending;
        s->coop_fade_ms = 0;
        s->coop_fade_dir = 0;
        s->coop_pending = 0;
        if (s->sky.veil && s->fade_ms == 0 && s->fade_opa != 0) {
            lv_obj_set_style_bg_opa(s->sky.veil, 0, 0);
            s->fade_opa = 0;
        }
        if (pend == 1u || pend == 2u) {
            chick_coop_enter(now);
            if (pend == 2u) chick_feed_trigger_hungry(&s->feed, now);
        } else if (pend == 3u || pend == 4u) {
            chick_coop_leave(now, pend == 4u);
        }
        return false;
    }
    if (!s->sky.veil || (s->coop_fade_dir == 0 && s->coop_fade_ms == 0)) return false;

    bool lock = chick_scene_cpu_acquire();
    s->coop_fade_ms += (int)s->coop_fade_dir * (int)dt;
    if (s->coop_fade_ms >= (int)CHICK_FEED_TRANSITION_MS) {
        s->coop_fade_ms = (int)CHICK_FEED_TRANSITION_MS;
        uint8_t pend = s->coop_pending;
        s->coop_pending = 0;
        s->coop_fade_dir = -1;
        if (pend == 1u || pend == 2u) {
            chick_coop_enter(now);
            if (pend == 2u) chick_feed_trigger_hungry(&s->feed, now);
        } else if (pend == 3u || pend == 4u) {
            chick_coop_leave(now, pend == 4u);
        }
    } else if (s->coop_fade_ms <= 0) {
        s->coop_fade_ms = 0;
        s->coop_fade_dir = 0;
    }

    float t = (float)s->coop_fade_ms / (float)CHICK_FEED_TRANSITION_MS;
    lv_opa_t opa = (lv_opa_t)(255.0f * t * t * (3.0f - 2.0f * t) + 0.5f);
    if (opa != s->fade_opa || (opa > 0 && s->fade_color != 0xf6f4e8u)) {
        lv_obj_set_style_bg_color(s->sky.veil, lv_color_hex(0xf6f4e8u), 0);
        lv_obj_set_style_bg_opa(s->sky.veil, opa, 0);
        s->fade_opa = opa;
        s->fade_color = 0xf6f4e8u;
    }
    chick_scene_cpu_release(lock);
    return s->coop_fade_dir > 0;
}

static void handle_feed_event(chick_feed_event_t fev, uint32_t now)
{
    chick_scene_rt_t *s = &g_chick_scene;
    uint32_t seed = now ^ s->fsm.rng_state;
    switch (fev) {
    case CHICK_FEED_EV_ADDED_FOOD:
        if (chick_store_set_food(&s->store, s->feed.food_level, true)) chick_store_save_nvs(&s->store);
        watch_audio_play(CHICK_SFX_CALL, 0, seed);
        if (s->feed.phase == CHICK_FEED_WALK_TO_BOWL) {
            chick_scene_play_direct_clip(CHICK_CLIP_WALK_RIGHT, 0, 1.0f, true);
        }
        break;
    case CHICK_FEED_EV_HAPPY_NO_EAT:
        if (chick_store_set_food(&s->store, s->feed.food_level, true)) chick_store_save_nvs(&s->store);
        watch_audio_play(CHICK_SFX_CHIRP, 0, seed);
        chick_scene_play_direct_clip(CHICK_CLIP_HAPPY, 0, 1.0f, false);
        break;
    case CHICK_FEED_EV_START_EAT:
        if (s->feed.phase == CHICK_FEED_WALK_TO_BOWL) {
            chick_scene_play_direct_clip(CHICK_CLIP_WALK_RIGHT, 0, 1.0f, true);
        } else {
            chick_scene_play_direct_clip(CHICK_CLIP_PECK_RIGHT, 0, 1.0f, false);
        }
        break;
    case CHICK_FEED_EV_ATE_ONE:
        if (chick_store_set_food(&s->store, s->feed.food_level, false)) chick_store_save_nvs(&s->store);
        s->fsm.energy = 100u;
        watch_audio_play(CHICK_SFX_CHIRP, 0, seed);
        chick_scene_play_direct_clip(CHICK_CLIP_HAPPY, 0, 1.0f, false);
        break;
    case CHICK_FEED_EV_EMPTY_LOOK:
        if (s->fsm.dressed_acc) {
            chick_scene_play_direct_clip(CHICK_CLIP_SAD, 0, 1.0f, false);
        } else {
            chick_scene_play_direct_clip(CHICK_CLIP_PECK_RIGHT, CHICK_LOOK, 1.0f, false);
        }
        break;
    case CHICK_FEED_EV_SWITCH_TO_MEADOW_FORAGE:
        /* Keep feed.scene in COOP_DAY until veil covers the swap; fade executes chick_coop_leave. */
        s->feed.scene = CHICK_WORLD_COOP_DAY;
        chick_coop_request_leave(now, true);
        break;
    default:
        break;
    }
}

void chick_coop_handle_touch(const chick_gesture_event_t *gev, uint32_t now)
{
    chick_scene_rt_t *s = &g_chick_scene;
    if (s->coop_fade_dir != 0) return;
    if (gev->type != CHICK_GESTURE_TAP_EMPTY && gev->type != CHICK_GESTURE_TAP_CHICK) return;

    chick_feed_event_t fev = CHICK_FEED_EV_NONE;
    if (chick_feed_on_tap(&s->feed, gev->x, gev->y, now, &fev)) {
        handle_feed_event(fev, now);
        chick_feed_view_sync(&s->feed_view);
        return;
    }
    /* Tapping the right meadow path exits Day Coop back to Meadow with warm fade. */
    if (gev->type == CHICK_GESTURE_TAP_EMPTY && gev->x >= 324 && gev->y >= 260) {
        chick_coop_request_leave(now, false);
        watch_audio_play(CHICK_SFX_CALL, 0, now ^ s->fsm.rng_state);
        return;
    }
    if (gev->type == CHICK_GESTURE_TAP_CHICK && s->feed.phase == CHICK_FEED_IDLE) {
        watch_audio_play(CHICK_SFX_CHIRP, 0, now ^ s->fsm.rng_state);
        chick_scene_play_direct_clip(CHICK_CLIP_HAPPY, 0, 1.0f, false);
    }
}

void chick_coop_tick(uint32_t dt, uint32_t now)
{
    chick_scene_rt_t *s = &g_chick_scene;
    bool new_frame = false;
    if (!s->player.finished) {
        bool held = chick_scene_cpu_acquire();
        new_frame = chick_player_tick(&s->player, dt);
        chick_scene_cpu_release(held);
    }
    chick_feed_phase_t prev_phase = s->feed.phase;
    float prev_fx = s->feed.pet_x;
    chick_feed_event_t fev = chick_feed_tick(&s->feed, dt, now, s->player.finished);
    if (fev != CHICK_FEED_EV_NONE) handle_feed_event(fev, now);
    if (s->feed.scene != CHICK_WORLD_COOP_DAY) return;
    if (s->feed.phase == CHICK_FEED_LEAVE_FOR_MEADOW && prev_phase != CHICK_FEED_LEAVE_FOR_MEADOW) {
        chick_scene_play_direct_clip(CHICK_CLIP_WALK_RIGHT, 0, 1.15f, true);
    } else if (s->feed.phase == CHICK_FEED_IDLE && prev_phase != CHICK_FEED_IDLE) {
        chick_scene_play_direct_clip(CHICK_CLIP_IDLE_LIFE, 0, CHICK_IDLE_SPEED, true);
    }
    s->fsm.pet_x = s->feed.pet_x;
    s->fsm.ground_y = 432;
    chick_feed_view_sync(&s->feed_view);
    if (new_frame || (int16_t)s->feed.pet_x != (int16_t)prev_fx) {
        chick_scene_sync_view((int16_t)s->fsm.pet_x, s->fsm.ground_y, 0.88f);
    }
}

void chick_coop_poll_step_rewards(uint32_t now)
{
    chick_scene_rt_t *s = &g_chick_scene;
    if (now - s->last_step_poll_ms < 5000u) return;
    s->last_step_poll_ms = now;
    uint32_t steps = 0;
    bool failed = false;
    if (!watch_steps_get(&steps, &failed)) return;
    uint32_t day = current_day_yyyymmdd();
    uint8_t bonus = 0;
    if (chick_store_apply_steps(&s->store, day, steps, &bonus)) {
        chick_store_save_nvs(&s->store);
        if (bonus > 0) {
            s->feed.food_level = s->store.food_level;
            uint16_t e = (uint16_t)s->fsm.energy + (uint16_t)bonus * 15u;
            s->fsm.energy = (uint8_t)(e > 100u ? 100u : e);
            chick_feed_view_sync(&s->feed_view);
            ESP_LOGI(TAG, "step milestone reward: +%u grain (bowl=%u/3, steps=%lu)",
                     (unsigned)bonus, (unsigned)s->store.food_level, (unsigned long)steps);
        }
    }
}
