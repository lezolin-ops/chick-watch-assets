/* Host tests for frame profiler toggle, tick throttling, and CBG1 lifecycle. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "chick_frame_prof.h"
#include "chick_tick_policy.h"
#include "chick_bg.h"
#include "lvgl.h"

static void test_frame_prof_toggle(void)
{
    chick_frame_prof_sample_t sample;
    memset(&sample, 0, sizeof(sample));

    assert(!chick_frame_prof_enabled());
    chick_frame_prof_note_decode_us(5000);
    chick_frame_prof_note_tick(0, 1000);
    assert(!chick_frame_prof_poll(2000, &sample));

    chick_frame_prof_set_enabled(true);
    assert(chick_frame_prof_enabled());
    chick_frame_prof_note_tick(1000, 800);
    chick_frame_prof_note_decode_us(120);
    chick_frame_prof_note_tick(1033, 900);
    chick_frame_prof_note_tick(1066, 700);
    assert(!chick_frame_prof_poll(1500, &sample));
    assert(chick_frame_prof_poll(2000, &sample));
    assert(sample.frames == 3);
    assert(sample.decode_us == 120);
    assert(sample.render_us == 2400);
    assert(sample.fps_x10 > 0);

    chick_frame_prof_set_enabled(false);
    assert(!chick_frame_prof_enabled());
    chick_frame_prof_note_tick(3000, 100);
    assert(!chick_frame_prof_poll(5000, &sample));
    puts("[PASS] frame profiler stays off by default, reports 1s windows, and drops samples when disabled");
}

static void test_tick_policy(void)
{
    chick_tick_hint_t h;
    memset(&h, 0, sizeof(h));
    h.player_busy = true;
    assert(chick_tick_period_ms(&h) == CHICK_TICK_ACTIVE_MS);

    memset(&h, 0, sizeof(h));
    h.sit_sleep_loop = true;
    h.player_busy = true; /* looping clip never finishes */
    assert(chick_tick_period_ms(&h) == CHICK_TICK_SLEEP_MS);

    memset(&h, 0, sizeof(h));
    h.doze_loop = true;
    h.player_busy = true;
    assert(chick_tick_period_ms(&h) == CHICK_TICK_SLEEP_MS);

    memset(&h, 0, sizeof(h));
    h.idle_rest_hold = true;
    assert(chick_tick_period_ms(&h) == CHICK_TICK_REST_MS);

    memset(&h, 0, sizeof(h));
    h.idle_rest_hold = true;
    h.pressed = true;
    assert(chick_tick_period_ms(&h) == CHICK_TICK_ACTIVE_MS);

    memset(&h, 0, sizeof(h));
    h.sit_sleep_loop = true;
    h.catch_visible = true;
    assert(chick_tick_period_ms(&h) == CHICK_TICK_ACTIVE_MS);

    memset(&h, 0, sizeof(h));
    h.weather_animating = true;
    assert(chick_tick_period_ms(&h) == CHICK_TICK_REST_MS);

    puts("[PASS] tick policy keeps 33ms for interaction/animation and throttles sleep/idle holds");
}

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *p)
{
    (void)a; (void)p;
    lv_display_flush_ready(d);
}

static void test_bg_lifecycle(void)
{
    lv_init();
    lv_display_t *disp = lv_display_create(410, 502);
    assert(disp);
    static uint8_t fb[410 * 20 * 2];
    lv_display_set_buffers(disp, fb, NULL, sizeof(fb), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);

    chick_bg_t bg;
    chick_bg_init(&bg, lv_screen_active(), NULL, NULL);
    assert(bg.img != NULL);
    assert(chick_bg_resident_bytes(&bg) == 0);
    assert(bg.loaded == CHICK_BG_NONE);

    chick_bg_apply(&bg, CHICK_BG_SUMMER_LAYERED, false, 446);
    assert(chick_bg_resident_bytes(&bg) == 0);
    assert(bg.active == CHICK_BG_SUMMER_LAYERED);

    chick_bg_apply(&bg, CHICK_BG_COOP_NIGHT, false, 412);
    assert(bg.loaded == CHICK_BG_COOP_NIGHT);
    assert(chick_bg_resident_bytes(&bg) == 410u * 502u * 2u);
    uint8_t *night_px = bg.pixels;
    assert(night_px != NULL);

    chick_bg_apply(&bg, CHICK_BG_WINTER_SNOW, false, 446);
    assert(bg.loaded == CHICK_BG_WINTER_SNOW);
    assert(bg.pixels == night_px); /* reuse the single shared buffer */
    assert(chick_bg_resident_bytes(&bg) == 410u * 502u * 2u);

    chick_bg_apply(&bg, CHICK_BG_SUMMER_LAYERED, false, 446);
    assert(bg.pixels == NULL);
    assert(bg.loaded == CHICK_BG_NONE);
    assert(chick_bg_resident_bytes(&bg) == 0);

    chick_bg_apply(&bg, CHICK_BG_COOP_DAY, false, 432);
    assert(bg.loaded == CHICK_BG_COOP_DAY);
    assert(chick_bg_resident_bytes(&bg) == 410u * 502u * 2u);

    chick_bg_release_pixels(&bg);
    assert(chick_bg_resident_bytes(&bg) == 0);
    puts("[PASS] CBG1 backgrounds decode on demand, reuse one buffer, and free when summer meadow is active");
}

int main(void)
{
    test_frame_prof_toggle();
    test_tick_policy();
    test_bg_lifecycle();
    puts("ALL PERF HOST TESTS PASSED!");
    return 0;
}
