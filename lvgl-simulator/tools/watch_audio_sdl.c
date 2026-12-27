/* macOS / desktop SDL2 Audio backend for watch_audio.h.
 * Runs the exact same chick_sfx procedural synthesizer as the ESP32-S3 firmware. */
#include "watch_audio.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>

static SDL_AudioDeviceID s_dev;
static chick_sfx_synth_t s_syn;
static bool s_enabled = WATCH_AUDIO_DEFAULT_ENABLED;
static uint8_t s_volume = WATCH_AUDIO_DEFAULT_VOLUME;
static bool s_night_quiet = false;

static void SDLCALL sdl_audio_cb(void *userdata, Uint8 *stream, int len)
{
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    size_t frames = (size_t)len / sizeof(int16_t);
    size_t rendered = 0;
    if (chick_sfx_is_active(&s_syn)) {
        rendered = chick_sfx_render(&s_syn, out, frames, s_volume);
    }
    if (rendered < frames) {
        memset(out + rendered, 0, (frames - rendered) * sizeof(int16_t));
    }
}

esp_err_t watch_audio_init(void)
{
    if (s_dev != 0) return ESP_OK;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "[watch_audio_sdl] SDL_INIT_AUDIO failed: %s\n", SDL_GetError());
        return -1;
    }
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq = CHICK_SFX_SAMPLE_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = sdl_audio_cb;

    s_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (s_dev == 0) {
        fprintf(stderr, "[watch_audio_sdl] SDL_OpenAudioDevice failed: %s\n", SDL_GetError());
        return -1;
    }
    SDL_PauseAudioDevice(s_dev, 0);
    printf("[watch_audio_sdl] ready (%dHz 16-bit mono, enabled=%d, vol=%u%%)\n",
           have.freq, (int)s_enabled, (unsigned)s_volume);
    return ESP_OK;
}

static void start_locked(chick_sfx_id_t id, uint8_t param, uint32_t seed)
{
    if (!s_dev) return;
    SDL_LockAudioDevice(s_dev);
    chick_sfx_start(&s_syn, id, param, seed);
    SDL_UnlockAudioDevice(s_dev);
}

void watch_audio_play(chick_sfx_id_t id, uint8_t param, uint32_t seed)
{
    if (id <= CHICK_SFX_NONE || id >= CHICK_SFX_COUNT) return;
    if (!s_dev || !s_enabled || s_night_quiet) return;
    start_locked(id, param, seed);
}

void watch_audio_play_preview(void)
{
    if (!s_dev || !s_enabled) return;
    start_locked(CHICK_SFX_TEST_TONE, 0, 0x5EED1234u);
}

void watch_audio_stop(void)
{
    if (!s_dev) return;
    SDL_LockAudioDevice(s_dev);
    chick_sfx_stop(&s_syn);
    SDL_UnlockAudioDevice(s_dev);
}

void watch_audio_set_night_quiet(bool quiet)
{
    bool prev = s_night_quiet;
    s_night_quiet = quiet;
    if (quiet && !prev) watch_audio_stop();
}

bool watch_audio_is_enabled(void) { return s_enabled; }
uint8_t watch_audio_get_volume(void) { return s_volume; }
bool watch_audio_is_ready(void) { return s_dev != 0; }

esp_err_t watch_audio_set_enabled(bool enabled)
{
    s_enabled = enabled;
    if (!enabled) watch_audio_stop();
    return ESP_OK;
}

esp_err_t watch_audio_set_volume(uint8_t volume, bool persist)
{
    (void)persist;
    if (volume < WATCH_AUDIO_MIN_VOLUME) volume = WATCH_AUDIO_MIN_VOLUME;
    if (volume > WATCH_AUDIO_MAX_VOLUME) volume = WATCH_AUDIO_MAX_VOLUME;
    if (s_dev) SDL_LockAudioDevice(s_dev);
    s_volume = volume;
    if (s_dev) SDL_UnlockAudioDevice(s_dev);
    return ESP_OK;
}
