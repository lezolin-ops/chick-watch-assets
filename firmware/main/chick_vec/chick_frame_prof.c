#include "chick_frame_prof.h"

#include <string.h>

static bool s_enabled;
static uint32_t s_window_start_ms;
static uint32_t s_ticks;
static uint32_t s_decode_us;
static uint32_t s_render_us;
static bool s_window_open;
static chick_frame_prof_sample_t s_last;
static bool s_have_sample;

void chick_frame_prof_set_enabled(bool enabled)
{
    s_enabled = enabled;
    s_window_start_ms = 0;
    s_ticks = 0;
    s_decode_us = 0;
    s_render_us = 0;
    s_window_open = false;
    s_have_sample = false;
    memset(&s_last, 0, sizeof(s_last));
}

bool chick_frame_prof_enabled(void)
{
    return s_enabled;
}

void chick_frame_prof_note_decode_us(uint32_t decode_us)
{
    if (!s_enabled) return;
    s_decode_us += decode_us;
}

void chick_frame_prof_note_tick(uint32_t now_ms, uint32_t render_us)
{
    if (!s_enabled) return;
    if (!s_window_open) {
        s_window_start_ms = now_ms;
        s_window_open = true;
    }
    s_ticks++;
    s_render_us += render_us;
}

bool chick_frame_prof_poll(uint32_t now_ms, chick_frame_prof_sample_t *out)
{
    if (!s_enabled || !s_window_open) return false;
    uint32_t elapsed = now_ms - s_window_start_ms;
    if (elapsed < CHICK_FRAME_PROF_WINDOW_MS) return false;

    chick_frame_prof_sample_t sample;
    sample.window_ms = elapsed ? elapsed : 1u;
    sample.frames = s_ticks;
    sample.decode_us = s_decode_us;
    sample.render_us = s_render_us;
    sample.fps_x10 = (uint32_t)((s_ticks * 10000ull) / sample.window_ms);

    s_last = sample;
    s_have_sample = true;
    s_window_start_ms = now_ms;
    s_ticks = 0;
    s_decode_us = 0;
    s_render_us = 0;
    if (out) *out = sample;
    return true;
}
