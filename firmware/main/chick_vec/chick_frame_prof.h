#pragma once
/* USB serial frame profiler: disabled by default, near-zero cost when off. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_FRAME_PROF_WINDOW_MS 1000u

typedef struct {
    uint32_t fps_x10;       /* actual scene ticks per second, tenths */
    uint32_t frames;        /* ticks in the last completed window */
    uint32_t decode_us;     /* tinfl/pack inflate time in the window */
    uint32_t render_us;     /* scene tick / LVGL sync time in the window */
    uint32_t window_ms;
} chick_frame_prof_sample_t;

void chick_frame_prof_set_enabled(bool enabled);
bool chick_frame_prof_enabled(void);

/* No-ops when disabled. decode_us accumulates inflate; render_us is one tick. */
void chick_frame_prof_note_decode_us(uint32_t decode_us);
void chick_frame_prof_note_tick(uint32_t now_ms, uint32_t render_us);

/* True once per window while enabled; fills the last completed sample. */
bool chick_frame_prof_poll(uint32_t now_ms, chick_frame_prof_sample_t *out);

#ifdef __cplusplus
}
#endif
