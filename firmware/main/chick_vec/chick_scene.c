/* Vector alpha chick runtime: CHIK v3 pack -> FSM/touch -> LVGL RGB565A8 image,
 * plus RTC day/night background switching (meadow by day, coop_sleep 23:00-07:00). */
#include "chick_scene.h"
#include "chick_player.h"
#include "chick_peck_dust.h"
#include "chick_touch.h"
#include "chick_fsm.h"
#include "chick_turn.h"
#include "chick_sky.h"
#include "chick_catch.h"
#include "chick_catch_view.h"

#include <string.h>
#include <stdlib.h>
#include <time.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "watch_weather.h"
#define chick_alloc(n) heap_caps_malloc((n), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define chick_free(p) heap_caps_free(p)
#else
#include <stdio.h>
#define chick_alloc(n) malloc(n)
#define chick_free(p) free(p)
#define ESP_LOGI(tag, ...) do { printf(__VA_ARGS__); puts(""); } while (0)
#define ESP_LOGE(tag, ...) do { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } while (0)
extern int chick_preview_minute(void);
extern int chick_preview_weather(void);
#endif
#include "watch_settings.h"
#include "watch_clock.h"
#include "watch_power.h"
#include "watch_audio.h"

#ifdef ESP_PLATFORM
static const char *TAG = "chick_vec";
#endif

#define CHICK_TICK_PERIOD_MS 33u

#ifdef ESP_PLATFORM
extern const uint8_t chick_alpha_assets_bin_start[] asm("_binary_chick_alpha_assets_bin_start");
extern const uint8_t chick_alpha_assets_bin_end[]   asm("_binary_chick_alpha_assets_bin_end");
extern const uint8_t bg_coop_sleep_bin_start[] asm("_binary_bg_coop_sleep_bin_start");
extern const uint8_t bg_coop_sleep_bin_end[]   asm("_binary_bg_coop_sleep_bin_end");
#else
static uint8_t *read_asset(const char *name, size_t *len)
{
    char path[2048];
    if (snprintf(path, sizeof(path), "%s/%s", CHICK_PREVIEW_ASSET_DIR, name) >= (int)sizeof(path)) return NULL;
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long size = ftell(fp);
    if (size <= 0 || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return NULL; }
    uint8_t *data = malloc((size_t)size);
    if (!data || fread(data, 1, (size_t)size, fp) != (size_t)size) { free(data); fclose(fp); return NULL; }
    fclose(fp); *len = (size_t)size; return data;
}
#endif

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
    int fade_ms;
    lv_opa_t fade_opa;

    lv_obj_t *parent;
    lv_obj_t *grain;
    bool grain_visible;
    int16_t grain_x, grain_y;
    lv_obj_t *coop_img;
    lv_image_dsc_t coop_dsc;
    uint8_t *coop_pixels;

    lv_obj_t *clouds[2];
    unsigned cloud_count;
    lv_obj_t *plants[4];
    unsigned plant_count;
    void (*pause_meadow)(bool);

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

static chick_scene_rt_t s;

static uint32_t now_ms(void)
{
#ifdef ESP_PLATFORM
    return (uint32_t)(esp_timer_get_time() / 1000LL);
#else
    return lv_tick_get();
#endif
}

static bool cpu_acquire(void)
{
    if (!WATCH_POWER_ENABLED) return false;
    if (!s.cpu && watch_power_client_create("chick_vec", WATCH_POWER_CPU, &s.cpu) != ESP_OK) return false;
    return watch_power_client_acquire(s.cpu) == ESP_OK;
}

static void cpu_release(bool held)
{
    if (held) watch_power_client_release(s.cpu);
}

static int scene_minute(chick_weather_t *weather)
{
#ifndef ESP_PLATFORM
    *weather=(chick_weather_t)chick_preview_weather();
    return chick_preview_minute();
#else
    *weather=SKY_CLEAR;
    if (!watch_clock_time_valid()) return 720;
    time_t now=time(NULL);
    struct tm t;
    localtime_r(&now,&t);
    if (t.tm_year+1900<2025) return 720;
    int minute=t.tm_hour*60+t.tm_min;
    if (!watch_weather_scene_sky(weather))
        *weather=chick_forecast(t.tm_year*366u+t.tm_yday,minute);
    return minute;
#endif
}

static void apply_background(bool night)
{
    if (s.coop_img) lv_obj_set_hidden(s.coop_img, !night);
    if (s.pause_meadow && WATCH_OPT_SCENE) s.pause_meadow(night || s.paused);
    for (unsigned i = 0; i < s.cloud_count; ++i) lv_obj_set_hidden(s.clouds[i], night);
    for (unsigned i = 0; i < s.plant_count; ++i) lv_obj_set_hidden(s.plants[i], night);
    ESP_LOGI(TAG, "background -> %s (ground_y=%d)", night ? "coop_sleep" : "morning_meadow", (int)s.fsm.ground_y);
}

static void update_day_night(uint32_t dt)
{
    chick_weather_t weather;
    int minute=scene_minute(&weather);
    int hour=minute/60;
    int night = (hour >= 0 && (hour >= 23 || hour < 7)) ? 1 : 0;
    bool snap=s.night<0 || s.paused;
    /* Reverse smoothly on a second request. Swap both scene and pose under
     * full cover. The foreground veil sits below the clock and never takes input. */
    if (snap) s.fade_ms=0;
    if (s.sky.veil && (snap || night!=s.night || s.fade_ms)) {
        bool lock=cpu_acquire();
        if (!snap) {
            s.fade_ms += night!=s.night ? (int)dt : -(int)dt;
            if (s.fade_ms<0) s.fade_ms=0;
            if (s.fade_ms>520) s.fade_ms=520;
        }
        float t=s.fade_ms/520.f;
        lv_opa_t opa=(lv_opa_t)(255*t*t*(3-2*t)+.5f);
        if (opa != s.fade_opa) {
            lv_obj_set_style_bg_color(s.sky.veil,lv_color_hex(0x20243c),0);
            lv_obj_set_style_bg_opa(s.sky.veil,opa,0);
            s.fade_opa = opa;
        }
        cpu_release(lock);
        if (!snap && night!=s.night && s.fade_ms<520) return;
    }
    if (night != s.night) {
        snap=true;
        s.night = night;
        /* Drop any in-flight daytime/night turn so a stale clip never resumes after scene swap. */
        s.turn.active = false;
        s.turn.rise = 0;
        s.turn.recover = 0;
        s.turn.pose = 0;
        apply_background(night == 1);
        watch_audio_set_night_quiet(night == 1);
    }
    /* FSM keeps its own night logic; invalid time is treated as daytime. */
    s.fsm.hour_of_day = (uint8_t)hour;
    if (night) weather=SKY_CLEAR;
    s.last_weather = (uint8_t)weather;
    uint32_t now=now_ms();
    chick_fsm_weather(&s.fsm,weather,now);
    bool splash = weather==SKY_AFTER && s.fsm.visited_pool && s.fsm.state==CHICK_STATE_ACTIVITY &&
                  s.fsm.activity==CHICK_FLUTTER && s.fsm.ground_y==POOL_Y &&
                  (int)s.fsm.pet_x==POOL_X && !s.turn.active;
    bool fireflies = night || (chick_light(minute).dark >= 110 && weather != SKY_RAIN && s.sky.shower < 40);
    bool animate = fireflies || (!night && (splash || weather==SKY_RAIN || s.sky.shower));
    bool held = animate && s.sky.phase!=now/100 && cpu_acquire();
    sky_update(&s.sky,minute,weather,now,splash,snap);
    s.fsm.shelter_opacity=s.sky.shower;
    cpu_release(held);
}

static void grain_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t box;
    lv_obj_get_coords(obj, &box);
    int w = (int)(box.x2 - box.x1 + 1);
    int h = (int)(box.y2 - box.y1 + 1);
    int cx = (int)box.x1 + w / 2;
    int cy = (int)box.y1 + h / 2;
    /* Soft shadow + natural 3-seed golden cluster */
    sky_box(l, cx - w / 2 + 1, cy + 1, w - 2, h / 2, LV_RADIUS_CIRCLE, 0x3b5822, 62);
    int gw = w * 42 / 100, gh = h * 46 / 100;
    if (gw < 4) gw = 4;
    if (gh < 3) gh = 3;
    sky_box(l, cx - gw - 1, cy - gh / 2, gw, gh, LV_RADIUS_CIRCLE, 0xe8b546, 255);
    sky_box(l, cx + 1,      cy - gh / 2 + 1, gw, gh, LV_RADIUS_CIRCLE, 0xf2c95c, 255);
    sky_box(l, cx - gw / 2, cy - gh + 1, gw, gh, LV_RADIUS_CIRCLE, 0xffe07a, 255);
}

static void sync_grain(void)
{
    bool visible = !s.night && s.fsm.forage &&
        (s.fsm.state == CHICK_STATE_IDLE || s.fsm.state == CHICK_STATE_AUTO_WALK ||
         (s.fsm.state == CHICK_STATE_ACTIVITY && s.fsm.activity == CHICK_SCRATCH) ||
         (s.fsm.state == CHICK_STATE_PECK && (s.turn.active || s.player.current_frame < 14)));
    if (visible == s.grain_visible && (!visible ||
        (s.grain_x == s.fsm.grain_x && s.grain_y == s.fsm.grain_y))) return;
    if (visible) {
        s.grain_x = s.fsm.grain_x;
        s.grain_y = s.fsm.grain_y;
        int w = (int)(18 * chick_meadow_scale(s.fsm.grain_y) + .5f);
        int h = (int)(11 * chick_meadow_scale(s.fsm.grain_y) + .5f);
        lv_obj_set_size(s.grain, w, h);
        lv_obj_set_pos(s.grain, s.fsm.grain_x - w / 2, s.fsm.grain_y - h / 2);
    }
    lv_obj_set_hidden(s.grain, !visible);
    s.grain_visible = visible;
}

static void apply_pending_anim(void)
{
    chick_anim_cmd_t cmd;
    if (!chick_fsm_take_anim_cmd(&s.fsm, &cmd)) {
        sync_grain();
        return;
    }
    if (cmd.speed_only) {
        if (s.turn.active) s.turn.next.speed = cmd.speed;
        else chick_player_set_speed(&s.player, cmd.speed);
        return;
    }
    if (chick_turn_queue(&s.turn,&s.player,cmd)) {
        sync_grain();
        return;
    }
    bool held = cpu_acquire();
    bool ok = chick_player_play_segment(&s.player, cmd.clip_id, cmd.seg_idx, cmd.speed, cmd.loop);
    cpu_release(held);
    sync_grain();
    if (ok) chick_view_sync(&s.view, &s.player, (int16_t)s.fsm.pet_x, s.fsm.ground_y,
                        chick_pose_scale(&s.fsm));
    else ESP_LOGE(TAG, "failed to start clip=%d seg=%u", (int)cmd.clip_id, (unsigned)cmd.seg_idx);
}

#ifndef ESP_PLATFORM
void chick_scene_preview_activity(unsigned action)
{
    if (!s.ready || s.paused || action<CHICK_LOOK || action>CHICK_FLUTTER) return;
    chick_fsm_preview_activity(&s.fsm, now_ms(), (chick_activity_t)action);
    apply_pending_anim();
}

void chick_scene_preview_peck(void)
{
    if (s.ready && !s.paused && chick_fsm_peck(&s.fsm, now_ms())) apply_pending_anim();
}

void chick_scene_preview_catch(void)
{
    if (!s.ready || s.paused) return;
    uint32_t now = now_ms();
    if (chick_fsm_is_sleeping(&s.fsm)) {
        chick_fsm_force_wake(&s.fsm, now);
        apply_pending_anim();
    }
    chick_weather_t weather;
    int minute = scene_minute(&weather);
    bool night = (s.night == 1);
    bool firefly = night || chick_light(minute).dark >= 140;
    chick_catch_spawn(&s.catch_rt, s.fsm.pet_x, s.fsm.ground_y, chick_pose_scale(&s.fsm), firefly, true);
    chick_catch_view_sync(&s.catch_view);
}
#endif

static bool catch_can_play(bool night, chick_weather_t weather)
{
    if (watch_settings_active() || s.fsm.forced_sleep) return false;
    if (!night && weather == SKY_RAIN) return false;
    if (s.fsm.state == CHICK_STATE_SIT_DOWN || s.fsm.state == CHICK_STATE_SIT_LOOP ||
        s.fsm.state == CHICK_STATE_SIT_UP || s.fsm.state == CHICK_STATE_NEST_WALK ||
        s.fsm.state == CHICK_STATE_DOZE || s.fsm.state == CHICK_STATE_ANGRY) {
        return false;
    }
    return true;
}

static void handle_catch_event(chick_catch_event_t cev, uint32_t now)
{
    uint32_t seed = now ^ s.fsm.rng_state;
    switch (cev) {
    case CHICK_CATCH_EV_POUNCE:
        watch_audio_play(CHICK_SFX_POUNCE, 0, seed);
        chick_fsm_catch_react(&s.fsm, now, CHICK_CATCH_ACT_POUNCE, s.catch_rt.facing_left);
        apply_pending_anim();
        break;
    case CHICK_CATCH_EV_HIT:
        watch_audio_play(CHICK_SFX_CATCH_HIT, s.catch_rt.combo, seed);
        chick_fsm_catch_react(&s.fsm, now, CHICK_CATCH_ACT_HIT, s.catch_rt.facing_left);
        apply_pending_anim();
        break;
    case CHICK_CATCH_EV_MISS:
        watch_audio_play(CHICK_SFX_CATCH_MISS, 0, seed);
        chick_fsm_catch_react(&s.fsm, now, CHICK_CATCH_ACT_MISS, s.catch_rt.facing_left);
        apply_pending_anim();
        break;
    case CHICK_CATCH_EV_CELEBRATE:
        watch_audio_play(CHICK_SFX_CATCH_CELEBRATE, 5, seed);
        chick_fsm_catch_react(&s.fsm, now, CHICK_CATCH_ACT_CELEBRATE, s.catch_rt.facing_left);
        apply_pending_anim();
        break;
    default:
        break;
    }
}

static void feed_touch(bool pressed)
{
    uint32_t now = now_ms();
    chick_touch_set_blocked(&s.touch, watch_settings_active());
    chick_rect_t hb = chick_fsm_get_hit_box(&s.fsm);
    chick_gesture_event_t gev = chick_touch_update(&s.touch, pressed, s.px, s.py, now, &hb);
    if (gev.type == CHICK_GESTURE_NONE) return;

    if ((gev.type == CHICK_GESTURE_TAP_EMPTY || gev.type == CHICK_GESTURE_TAP_CHICK) &&
        chick_catch_is_active(&s.catch_rt)) {
        chick_catch_event_t cev = CHICK_CATCH_EV_NONE;
        if (chick_catch_on_tap(&s.catch_rt, gev.x, gev.y, s.fsm.pet_x, s.fsm.ground_y,
                               chick_pose_scale(&s.fsm), &cev)) {
            handle_catch_event(cev, now);
            chick_catch_view_sync(&s.catch_view);
            return;
        }
    }

    if (gev.type == CHICK_GESTURE_TAP_EMPTY && !chick_catch_is_active(&s.catch_rt)) {
        chick_weather_t weather;
        int minute = scene_minute(&weather);
        bool night = (s.night == 1);
        if (night) weather = SKY_CLEAR;
        bool firefly = night || chick_light(minute).dark >= 140;
        if (chick_catch_check_double_tap(&s.catch_rt, gev.x, gev.y, now,
                                         s.fsm.pet_x, s.fsm.ground_y, chick_pose_scale(&s.fsm),
                                         firefly, catch_can_play(night, weather))) {
            watch_audio_play(CHICK_SFX_CALL, 0, now ^ s.fsm.rng_state);
            chick_catch_view_sync(&s.catch_view);
            return;
        }
    }

    chick_state_t prev_state = s.fsm.state;
    chick_prio_t prev_prio = s.fsm.prio;
    chick_fsm_on_gesture(&s.fsm, &gev, now);

    uint32_t seed = now ^ s.fsm.rng_state;
    switch (gev.type) {
    case CHICK_GESTURE_TAP_CHICK:
        if (s.fsm.state == CHICK_STATE_SURPRISE_WAKE && prev_state != CHICK_STATE_SURPRISE_WAKE) {
            watch_audio_play(CHICK_SFX_SURPRISE, 0, seed);
        } else if (s.fsm.state == CHICK_STATE_TAP_REACT && prev_state != CHICK_STATE_TAP_REACT) {
            watch_audio_play(CHICK_SFX_CHIRP, 0, seed);
        } else if (s.fsm.state == CHICK_STATE_TAP_REACT &&
                   s.fsm.pending_cmd.changed && s.fsm.pending_cmd.speed_only) {
            watch_audio_play(CHICK_SFX_CHIRP_HURRY, 0, seed);
        }
        break;
    case CHICK_GESTURE_MULTI_TAP_ANGRY:
        if (s.fsm.state == CHICK_STATE_ANGRY && prev_prio <= CHICK_PRIO_ANGRY) {
            watch_audio_play(CHICK_SFX_ANGRY, 0, seed);
        }
        break;
    case CHICK_GESTURE_LONG_PRESS_START:
        watch_audio_play(CHICK_SFX_SOOTHE, 0, seed);
        break;
    case CHICK_GESTURE_TAP_EMPTY:
        if (prev_prio <= CHICK_PRIO_TAP_EMPTY &&
            (s.fsm.state == CHICK_STATE_CALL_WALK || s.fsm.state == CHICK_STATE_CALL_ARRIVE)) {
            watch_audio_play(CHICK_SFX_CALL, 0, seed);
        }
        break;
    default:
        break;
    }

    apply_pending_anim();
}

static void touch_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (!indev || s.paused) return;
    lv_point_t pt;
    lv_indev_get_point(indev, &pt);
    if (code == LV_EVENT_PRESS_LOST) {
        s.pressed = false;
        if (s.fsm.long_press_held) {
            chick_gesture_event_t release = { .type = CHICK_GESTURE_LONG_PRESS_END };
            chick_fsm_on_gesture(&s.fsm, &release, now_ms());
        }
        chick_touch_init(&s.touch);
        return;
    }
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING) {
        s.pressed = true;
        s.px = (int16_t)pt.x;
        s.py = (int16_t)pt.y;
    } else if (code == LV_EVENT_RELEASED) {
        s.pressed = false;
    }
    feed_touch(s.pressed);
}

static void tick_cb(lv_timer_t *t)
{
    (void)t;
    if (s.paused || !s.ready) return;
    uint32_t now = now_ms();
    uint32_t dt = now - s.last_tick_ms;
    s.last_tick_ms = now;
    if (dt > 200u) dt = 200u;

    if (s.pressed) feed_touch(true);
    float prev_scale = chick_pose_scale(&s.fsm);
    update_day_night(dt);

    bool turning = false;
    bool new_frame = false;
    if (s.turn.active && s.fsm.was_night == (s.night == 1)) {
        turning = true;
        bool held = cpu_acquire();
        bool ok = chick_turn_step(&s.turn,&s.player,s.fsm.prio >= CHICK_PRIO_TAP_EMPTY);
        cpu_release(held);
        if (ok) {
            new_frame = true;
        } else {
            s.turn.active = false;
            turning = false;
            ESP_LOGE(TAG, "turn playback failed");
        }
    } else if (!s.player.finished) {
        bool held = cpu_acquire();
        new_frame = chick_player_tick(&s.player, dt);
        if (new_frame && s.fsm.state == CHICK_STATE_PECK)
            chick_peck_dust(&s.player, s.fsm.rng_state);
        cpu_release(held);
    }

    float prev_x = s.fsm.pet_x;
    int16_t prev_g = s.fsm.ground_y;
    int16_t prev_jump = (int16_t)(s.catch_rt.jump_offset_y >= 0.0f ? s.catch_rt.jump_offset_y + 0.5f : s.catch_rt.jump_offset_y - 0.5f);
    int16_t prev_dx = (int16_t)(s.catch_rt.pounce_dx >= 0.0f ? s.catch_rt.pounce_dx + 0.5f : s.catch_rt.pounce_dx - 0.5f);
    if (!turning) {
        chick_fsm_tick(&s.fsm, dt, now, s.player.finished);
        apply_pending_anim();
    }

    chick_weather_t weather;
    int minute = scene_minute(&weather);
    bool night = (s.night == 1);
    if (night) weather = SKY_CLEAR;
    bool firefly = night || chick_light(minute).dark >= 140;
    chick_catch_event_t cev = chick_catch_tick(&s.catch_rt, dt, now, s.fsm.pet_x, s.fsm.ground_y,
                                               chick_pose_scale(&s.fsm), night, firefly,
                                               night || weather != SKY_RAIN,
                                               catch_can_play(night, weather));
    if (cev != CHICK_CATCH_EV_NONE) handle_catch_event(cev, now);
    /* Naturally turn the chick's gaze toward the flying butterfly/firefly while idling. */
    if (s.catch_rt.phase == CHICK_CATCH_FLYING && s.fsm.state == CHICK_STATE_IDLE &&
        !s.turn.active && !s.fsm.forage && s.fsm.facing_left != s.catch_rt.facing_left) {
        s.fsm.facing_left = s.catch_rt.facing_left;
        s.fsm.profile_rest = true;
        s.fsm.pending_cmd = (chick_anim_cmd_t){
            .changed = true,
            .clip_id = s.fsm.facing_left ? CHICK_CLIP_PECK_LEFT : CHICK_CLIP_PECK_RIGHT,
            .seg_idx = CHICK_SEG_PROFILE_REST,
            .speed = 1.0f,
            .loop = false,
            .speed_only = false,
        };
        apply_pending_anim();
    }
    if (chick_catch_is_visible(&s.catch_rt)) {
        bool held = cpu_acquire();
        chick_catch_view_sync(&s.catch_view);
        cpu_release(held);
    } else if (s.catch_view.has_dirty) {
        chick_catch_view_sync(&s.catch_view);
    }

    int16_t jump_y = (int16_t)(s.catch_rt.jump_offset_y >= 0.0f ? s.catch_rt.jump_offset_y + 0.5f : s.catch_rt.jump_offset_y - 0.5f);
    int16_t pounce_dx = (int16_t)(s.catch_rt.pounce_dx >= 0.0f ? s.catch_rt.pounce_dx + 0.5f : s.catch_rt.pounce_dx - 0.5f);
    if (new_frame || prev_scale != chick_pose_scale(&s.fsm) ||
        (int16_t)s.fsm.pet_x != (int16_t)prev_x || s.fsm.ground_y != prev_g ||
        jump_y != prev_jump || pounce_dx != prev_dx) {
        chick_view_sync(&s.view, &s.player, (int16_t)(s.fsm.pet_x + pounce_dx), (int16_t)(s.fsm.ground_y - jump_y),
                        chick_pose_scale(&s.fsm));
    }
}

static bool decode_coop(const uint8_t *src, size_t len)
{
    if (!src) return false;
    if (len < 16 || memcmp(src, "CBG1", 4) != 0) return false;
    uint16_t w, h;
    uint32_t raw_len, def_len;
    memcpy(&w, src + 4, 2);
    memcpy(&h, src + 6, 2);
    memcpy(&raw_len, src + 8, 4);
    memcpy(&def_len, src + 12, 4);
    if (w != 410 || h != 502 || raw_len != (uint32_t)w * h * 2u || 16u + def_len > len) return false;
    s.coop_pixels = chick_alloc(raw_len);
    if (!s.coop_pixels) return false;
    bool held = cpu_acquire();
    bool ok = chick_inflate_raw(src + 16, def_len, s.coop_pixels, raw_len);
    cpu_release(held);
    if (!ok) { chick_free(s.coop_pixels); s.coop_pixels = NULL; return false; }
    memset(&s.coop_dsc, 0, sizeof(s.coop_dsc));
    s.coop_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    s.coop_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    s.coop_dsc.header.w = w;
    s.coop_dsc.header.h = h;
    s.coop_dsc.header.stride = (uint32_t)w * 2u;
    s.coop_dsc.data_size = raw_len;
    s.coop_dsc.data = s.coop_pixels;
    return true;
}

void chick_scene_create(lv_obj_t *parent)
{
    memset(&s, 0, sizeof(s));
    s.parent = parent;
    s.night = -1;

#ifdef ESP_PLATFORM
    const uint8_t *blob = chick_alpha_assets_bin_start;
    size_t blob_len = (size_t)(chick_alpha_assets_bin_end - chick_alpha_assets_bin_start);
#else
    size_t blob_len = 0;
    const uint8_t *blob = read_asset("chick_alpha_assets.bin", &blob_len);
#endif
    if (!chick_pack_init(&s.pack, blob, blob_len)) {
        ESP_LOGE(TAG, "CHIK v3 asset pack invalid (%u bytes)", (unsigned)blob_len);
        return;
    }
    s.pack_bytes = (uint32_t)blob_len;

#ifdef ESP_PLATFORM
    bool coop_ok = decode_coop(bg_coop_sleep_bin_start, (size_t)(bg_coop_sleep_bin_end - bg_coop_sleep_bin_start));
#else
    size_t coop_len = 0;
    uint8_t *coop_blob = read_asset("bg_coop_sleep.bin", &coop_len);
    bool coop_ok = decode_coop(coop_blob, coop_len);
    free(coop_blob);
#endif
    if (coop_ok) {
        s.coop_img = lv_image_create(parent);
        lv_image_set_src(s.coop_img, &s.coop_dsc);
        lv_obj_set_pos(s.coop_img, 0, 0);
        lv_obj_set_clickable(s.coop_img, false);
        lv_obj_set_hidden(s.coop_img, true);
    } else {
        ESP_LOGE(TAG, "coop_sleep background decode failed");
    }

    size_t max_px = s.pack.hdr->max_frame_px;
    size_t max_rle = s.pack.hdr->max_rle_buf;
    uint8_t *idx = chick_alloc(max_px);
    uint8_t *b0 = chick_alloc(max_px * 3u);
    uint8_t *b1 = chick_alloc(max_px * 3u);
    uint8_t *rle = chick_alloc(max_rle);
    if (!idx || !b0 || !b1 || !rle) {
        chick_free(idx); chick_free(b0); chick_free(b1); chick_free(rle);
        ESP_LOGE(TAG, "PSRAM allocation failed");
        return;
    }
    if (!chick_player_init(&s.player, &s.pack, idx, max_px, b0, b1, rle, max_rle)) {
        chick_free(idx); chick_free(b0); chick_free(b1); chick_free(rle);
        ESP_LOGE(TAG, "player init failed");
        return;
    }
    chick_touch_init(&s.touch);

    uint32_t now = now_ms();
    chick_weather_t weather;
    int minute=scene_minute(&weather);
    int hour=minute/60;
    chick_fsm_init(&s.fsm, now, hour < 0 ? 12u : (uint8_t)hour, now ^ 0x13579BDFu);

    s.sky.back=sky_layer(parent,&s.sky);
    s.grain = lv_obj_create(parent);
    lv_obj_remove_style_all(s.grain);
    lv_obj_set_clickable(s.grain, false);
    lv_obj_set_scrollable(s.grain, false);
    lv_obj_add_event_cb(s.grain, grain_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_set_hidden(s.grain, true);
    chick_view_init(&s.view, parent);
    chick_catch_init(&s.catch_rt, now, now ^ 0x9E3779B9u);
    chick_catch_view_init(&s.catch_view, parent, &s.catch_rt, &s.fsm);

    /* Full-screen touch layer under the foreground; clock labels are not clickable. */
    lv_obj_t *touch_layer = lv_obj_create(parent);
    lv_obj_remove_style_all(touch_layer);
    lv_obj_set_size(touch_layer, 410, 502);
    lv_obj_set_pos(touch_layer, 0, 0);
    lv_obj_set_clickable(touch_layer, true);
    lv_obj_set_scrollable(touch_layer, false);
    lv_obj_add_event_cb(touch_layer, touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(touch_layer, touch_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(touch_layer, touch_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(touch_layer, touch_cb, LV_EVENT_PRESS_LOST, NULL);
    /* Keep the touch layer above the chick but it is transparent; foreground is not clickable. */
    s.ready = true;

    update_day_night(0);
    apply_pending_anim();
    s.last_tick_ms = now_ms();
    s.timer = lv_timer_create(tick_cb, CHICK_TICK_PERIOD_MS, NULL);
    ESP_LOGI(TAG, "vector chick ready: pack %u bytes, PSRAM buffers %u KB",
             (unsigned)blob_len, (unsigned)((max_px * 7u + max_rle + 411640u) / 1024u));
}

void chick_scene_bind_foreground(lv_obj_t *const *clouds, unsigned cloud_count,
                                 lv_obj_t *const *plants, unsigned plant_count,
                                 void (*pause_meadow)(bool))
{
    if (!s.sky.veil) s.sky.veil=sky_layer(s.parent,&s.sky);
    s.pause_meadow = pause_meadow;
    s.cloud_count = cloud_count > 2 ? 2 : cloud_count;
    for (unsigned i = 0; i < s.cloud_count; ++i) s.clouds[i] = clouds[i];
    s.plant_count = plant_count > 4 ? 4 : plant_count;
    for (unsigned i = 0; i < s.plant_count; ++i) s.plants[i] = plants[i];
    if (s.night >= 0) apply_background(s.night == 1);
}

void chick_scene_set_paused(bool paused)
{
    if (!s.ready || paused == s.paused) return;
    if (paused) {
        s.paused_at = now_ms();
        s.pressed = false;
        watch_audio_stop();
        if (s.fsm.long_press_held) {
            chick_gesture_event_t release = { .type = CHICK_GESTURE_LONG_PRESS_END };
            chick_fsm_on_gesture(&s.fsm, &release, s.paused_at);
        }
        chick_touch_init(&s.touch);
        chick_catch_cancel(&s.catch_rt, s.paused_at);
        chick_catch_view_sync(&s.catch_view);
        lv_timer_pause(s.timer);
    } else {
        /* Compensate FSM wall-clock timers using the same monotonic timebase as now_ms(). */
        uint32_t now = now_ms();
        uint32_t dt = now - s.paused_at;
        s.fsm.last_interact_ms += dt;
        s.fsm.state_enter_ms += dt;
        s.fsm.next_auto_ms += dt;
        if (s.fsm.idle_rest_duration_ms) s.fsm.idle_rest_started_ms += dt;
        if (s.fsm.sit_release_ms) s.fsm.sit_release_ms += dt;
        if (s.fsm.night_wake_buffer) s.fsm.night_wake_buffer_ms += dt;
        chick_catch_shift_time(&s.catch_rt, dt);
        s.last_tick_ms = now;
        update_day_night(0);
        chick_fsm_resume_day(&s.fsm, s.last_tick_ms, dt);
        apply_pending_anim();
        lv_timer_resume(s.timer);
    }
    s.paused = paused;
    if (s.pause_meadow && WATCH_OPT_SCENE) s.pause_meadow(paused || s.night == 1);
}

void chick_scene_force_sleep(void)
{
    if (!s.ready) return;
    chick_fsm_force_sleep(&s.fsm, now_ms());
    apply_pending_anim();
}

void chick_scene_force_wake(void)
{
    if (!s.ready) return;
    chick_fsm_force_wake(&s.fsm, now_ms());
    apply_pending_anim();
}

pet_sleep_phase_t chick_scene_sleep_phase(void)
{
    if (!s.ready) return SLEEP_NONE;
    switch (s.fsm.state) {
    case CHICK_STATE_SIT_DOWN: return SLEEP_ENTER;
    case CHICK_STATE_SIT_LOOP: return SLEEP_LOOP;
    case CHICK_STATE_SIT_UP:
    case CHICK_STATE_SURPRISE_WAKE: return SLEEP_EXIT;
    default: return SLEEP_NONE;
    }
}

bool chick_scene_ready(void) { return s.ready; }

bool chick_scene_get_diag(chick_scene_diag_t *out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->ready = s.ready;
    out->uptime_ms = now_ms();
    if (!s.ready) return false;
    out->night = (s.night == 1);
    out->paused = s.paused;
    out->fsm_state = (uint8_t)s.fsm.state;
    out->sleep_phase = (uint8_t)chick_scene_sleep_phase();
    out->weather = s.last_weather;
    out->catch_active = chick_catch_is_active(&s.catch_rt);
    out->catch_firefly = s.catch_rt.firefly;
    out->pet_x = (int16_t)s.fsm.pet_x;
    out->ground_y = s.fsm.ground_y;
    chick_rect_t hb = chick_fsm_get_hit_box(&s.fsm);
    out->hit_x1 = hb.x1;
    out->hit_y1 = hb.y1;
    out->hit_x2 = hb.x2;
    out->hit_y2 = hb.y2;
    out->pack_bytes = s.pack_bytes;
    return true;
}
