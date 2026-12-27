#pragma once
/* Unified interaction audio API:
 * - ESP32-S3 firmware: TX-only I2S + ES8311 DAC + PA GPIO46 with 1.5s auto-suspend
 * - macOS simulator:   SDL2 Audio running the exact same chick_sfx synthesizer */
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "chick_vec/chick_sfx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WATCH_AUDIO_DEFAULT_ENABLED true
#define WATCH_AUDIO_DEFAULT_VOLUME  60u
#define WATCH_AUDIO_MIN_VOLUME      10u
#define WATCH_AUDIO_MAX_VOLUME      100u

/* Load saved audio preferences from NVS and initialize worker/backend (keeps hardware suspended). */
esp_err_t watch_audio_init(void);

/* Non-blocking interactive SFX trigger (ignored when muted or in night-quiet window). */
void watch_audio_play(chick_sfx_id_t id, uint8_t param, uint32_t seed);

/* Audition preview tone from Settings (ignores night-quiet so volume can be tested at night). */
void watch_audio_play_preview(void);

/* Immediately stop active playback and suspend codec/PA/I2S (clock/blank/settings entry). */
void watch_audio_stop(void);

/* Gate interactive SFX during night coop hours (23:00-07:00). */
void watch_audio_set_night_quiet(bool quiet);

bool watch_audio_is_enabled(void);
uint8_t watch_audio_get_volume(void);
bool watch_audio_is_ready(void);

/* Persist enabled/volume to NVS; runtime state changes only on commit success (unless persist=false). */
esp_err_t watch_audio_set_enabled(bool enabled);
esp_err_t watch_audio_set_volume(uint8_t volume, bool persist);

#ifdef __cplusplus
}
#endif
