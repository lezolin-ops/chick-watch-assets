#include "chick_battle_runtime.h"
#include "chick_battle.h"
#include "chick_battle_view.h"
#include "chick_sfx.h"
#include "watch_audio.h"
#include "watch_power.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_log.h"
extern const uint8_t battle_stage1_bin_start[] asm("_binary_battle_stage1_bin_start");
extern const uint8_t battle_stage1_bin_end[]   asm("_binary_battle_stage1_bin_end");
static const char *TAG = "chick_battle";
#else
extern uint8_t *chick_bg_read_host_asset(const char *name, size_t *len);
#endif

static chick_battle_t s_battle;
static chick_battle_view_t s_view;
static bool s_ready;
static bool s_active;
static bool s_req_start;
static bool s_req_stop;
static uint8_t *s_host_blob;
static size_t s_host_len;
static watch_power_client_t s_power;

static const uint8_t *battle_blob(size_t *len)
{
#ifdef ESP_PLATFORM
    *len = (size_t)(battle_stage1_bin_end - battle_stage1_bin_start);
    return battle_stage1_bin_start;
#else
    if (!s_host_blob) s_host_blob = chick_bg_read_host_asset("battle_stage1.bin", &s_host_len);
    *len = s_host_len;
    return s_host_blob;
#endif
}

static chick_sfx_id_t map_sfx(chick_battle_sfx_t id)
{
    switch (id) {
    case CHICK_BATTLE_SFX_PARRY: return CHICK_SFX_BATTLE_PARRY;
    case CHICK_BATTLE_SFX_PERFECT: return CHICK_SFX_BATTLE_PERFECT;
    case CHICK_BATTLE_SFX_HIT: return CHICK_SFX_BATTLE_HIT;
    case CHICK_BATTLE_SFX_DANGER: return CHICK_SFX_BATTLE_DANGER;
    case CHICK_BATTLE_SFX_STAGGER: return CHICK_SFX_BATTLE_STAGGER;
    case CHICK_BATTLE_SFX_EVOLVE: return CHICK_SFX_BATTLE_EVOLVE;
    case CHICK_BATTLE_SFX_QTE: return CHICK_SFX_BATTLE_QTE;
    case CHICK_BATTLE_SFX_HEAL: return CHICK_SFX_BATTLE_HEAL;
    case CHICK_BATTLE_SFX_CHIRP: return CHICK_SFX_CHIRP;
    case CHICK_BATTLE_SFX_DODGE: return CHICK_SFX_BATTLE_DODGE;
    case CHICK_BATTLE_SFX_WIN: return CHICK_SFX_CATCH_CELEBRATE;
    case CHICK_BATTLE_SFX_LOSE: return CHICK_SFX_CATCH_MISS;
    default: return CHICK_SFX_NONE;
    }
}

void chick_battle_runtime_create(lv_obj_t *parent)
{
    size_t len = 0;
    const uint8_t *blob = battle_blob(&len);
    if (!blob || !chick_battle_view_init(&s_view, parent, blob, len)) {
#ifdef ESP_PLATFORM
        ESP_LOGE(TAG, "battle pack missing or invalid");
#endif
        s_ready = false;
        return;
    }
    chick_battle_init(&s_battle, 0x51A7C3D1u);
    chick_battle_view_bind(&s_view, &s_battle);
    s_ready = true;
#if defined(CHICK_BOOT_BATTLE) && CHICK_BOOT_BATTLE
    s_req_start = true;
#endif
}

bool chick_battle_runtime_start(void)
{
    if (!s_ready) return false;
    if (s_active) return true;
    chick_battle_reset(&s_battle);
    if (!chick_battle_view_show(&s_view)) {
#ifdef ESP_PLATFORM
        ESP_LOGE(TAG, "battle start failed (psram_free=%lu, psram_largest=%lu)",
                 (unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT),
                 (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#endif
        return false;
    }
    if (!s_power) {
        watch_power_client_create("chick_battle", WATCH_POWER_CPU | WATCH_POWER_AWAKE, &s_power);
    }
    if (s_power) watch_power_client_acquire(s_power);
    s_active = true;
    chick_battle_view_draw(&s_view);
#ifdef ESP_PLATFORM
    ESP_LOGI(TAG, "battle started (resident=%lu, psram_free=%lu)",
             (unsigned long)chick_battle_assets_resident_bytes(&s_view.assets),
             (unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#endif
    return true;
}

void chick_battle_runtime_stop(void)
{
    if (!s_active) return;
    chick_battle_view_hide(&s_view);
    if (s_power) watch_power_client_release(s_power);
    s_active = false;
    s_battle.exit_requested = false;
}

bool chick_battle_runtime_active(void) { return s_active; }

void chick_battle_request_start(void) { s_req_start = true; }
void chick_battle_request_stop(void) { s_req_stop = true; }

void chick_battle_runtime_poll_requests(void)
{
    if (s_req_stop) {
        s_req_stop = false;
        chick_battle_runtime_stop();
    }
    if (s_req_start) {
        s_req_start = false;
        chick_battle_runtime_start();
    }
}

void chick_battle_runtime_tick(uint32_t dt_ms)
{
    chick_battle_runtime_poll_requests();
    if (!s_active) return;
    chick_battle_tick(&s_battle, dt_ms);
    chick_battle_sfx_t sfx = chick_battle_take_sfx(&s_battle);
    if (sfx != CHICK_BATTLE_SFX_NONE) {
        chick_sfx_id_t id = map_sfx(sfx);
        if (id != CHICK_SFX_NONE) watch_audio_play(id, 0, s_battle.now_ms);
    }
    if (s_battle.exit_requested) {
        chick_battle_runtime_stop();
        return;
    }
    chick_battle_view_draw(&s_view);
}

bool chick_battle_runtime_touch(bool pressed, int16_t x, int16_t y)
{
    if (!s_active) return false;
    chick_battle_pointer(&s_battle, pressed, x, y);
    return true;
}

lv_obj_t *chick_battle_runtime_layer(void)
{
    return s_view.layer;
}
