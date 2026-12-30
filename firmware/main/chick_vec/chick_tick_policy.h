#pragma once
/* Active-screen LVGL timer cadence. Host/visual regression keeps 33 ms. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_TICK_ACTIVE_MS 33u
#define CHICK_TICK_SLEEP_MS  80u
#define CHICK_TICK_REST_MS   100u

typedef struct {
    bool pressed;
    bool fading;
    bool catch_visible;
    bool weather_animating; /* rain / splash / fireflies: sky step is 100 ms */
    bool sit_sleep_loop;
    bool doze_loop;
    bool idle_rest_hold;
    bool player_busy;       /* clip still decoding frames */
} chick_tick_hint_t;

static inline uint32_t chick_tick_period_ms(const chick_tick_hint_t *h)
{
    if (!h) return CHICK_TICK_ACTIVE_MS;
    if (h->pressed || h->fading || h->catch_visible)
        return CHICK_TICK_ACTIVE_MS;
    /* Looping sleep/doze clips stay unfinished; throttle before player_busy. */
    if (h->sit_sleep_loop || h->doze_loop)
        return CHICK_TICK_SLEEP_MS;
    if (h->player_busy)
        return CHICK_TICK_ACTIVE_MS;
    if (h->idle_rest_hold || h->weather_animating)
        return CHICK_TICK_REST_MS;
    return CHICK_TICK_ACTIVE_MS;
}

#ifdef __cplusplus
}
#endif
