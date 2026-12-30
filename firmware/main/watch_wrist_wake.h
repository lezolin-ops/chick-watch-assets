#pragma once
/* Pure-C, zero-heap wrist-raise-to-wake detector piggybacking on the QMI8658
 * 12.5 Hz accelerometer stream (±2g = 16384 LSB/g; screen-up flat az ~= -16384).
 * Requires a deliberate arm-down -> screen-up rotation within 0.12..1.50 s
 * followed by >= 160 ms steady viewing hold, rejecting desk taps and walking swing. */
#include <stdbool.h>
#include <stdint.h>

#define WRIST_WAKE_ARM_AZ         (-6500)     /* > ~66 deg from screen-up: arm down / side */
#define WRIST_WAKE_VIEW_AZ        (-9800)     /* <= ~53 deg from screen-up: viewing watch */
#define WRIST_WAKE_VIEW_XY_MAX    11500
#define WRIST_WAKE_MAG2_MIN       131533824LL /* (0.70 * 16384)^2 */
#define WRIST_WAKE_MAG2_MAX       564385792LL /* (1.45 * 16384)^2 */
#define WRIST_WAKE_MIN_GESTURE_US 120000LL
#define WRIST_WAKE_MAX_GESTURE_US 1500000LL
#define WRIST_WAKE_HOLD_US        160000LL
#define WRIST_WAKE_COOLDOWN_US    2500000LL

typedef struct {
    bool armed;
    bool holding;
    int64_t armed_us;
    int64_t hold_since_us;
    int64_t cooldown_until_us;
} watch_wrist_wake_t;

static inline void watch_wrist_wake_init(watch_wrist_wake_t *w)
{
    if (!w) return;
    w->armed = false;
    w->holding = false;
    w->armed_us = 0;
    w->hold_since_us = 0;
    w->cooldown_until_us = 0;
}

static inline int32_t watch_wrist_abs16(int16_t v)
{
    int32_t x = (int32_t)v;
    return x < 0 ? -x : x;
}

static inline bool watch_wrist_wake_sample(watch_wrist_wake_t *w,
                                           int16_t ax, int16_t ay, int16_t az,
                                           int64_t now_us, bool blanked)
{
    if (!w) return false;
    if (!blanked) {
        /* Reset while screen is active; short cooldown avoids instant re-wake on blanking. */
        w->armed = false;
        w->holding = false;
        w->cooldown_until_us = now_us + 800000LL;
        return false;
    }
    if (now_us < w->cooldown_until_us) {
        w->armed = false;
        w->holding = false;
        return false;
    }

    int64_t mag2 = (int64_t)ax * (int64_t)ax +
                   (int64_t)ay * (int64_t)ay +
                   (int64_t)az * (int64_t)az;
    bool steady_1g = (mag2 >= WRIST_WAKE_MAG2_MIN && mag2 <= WRIST_WAKE_MAG2_MAX);

    if (az > WRIST_WAKE_ARM_AZ) {
        /* Wrist is lowered / turned away: arm detector and refresh timestamp. */
        w->armed = true;
        w->armed_us = now_us;
        w->holding = false;
        return false;
    }

    if (!w->armed) return false;

    int64_t since_arm = now_us - w->armed_us;
    if (since_arm > WRIST_WAKE_MAX_GESTURE_US) {
        w->armed = false;
        w->holding = false;
        return false;
    }

    bool viewing = steady_1g &&
                   az <= WRIST_WAKE_VIEW_AZ &&
                   watch_wrist_abs16(ax) <= WRIST_WAKE_VIEW_XY_MAX &&
                   watch_wrist_abs16(ay) <= WRIST_WAKE_VIEW_XY_MAX;

    if (!viewing) {
        w->holding = false;
        return false;
    }

    if (!w->holding) {
        if (since_arm < WRIST_WAKE_MIN_GESTURE_US) return false;
        w->holding = true;
        w->hold_since_us = now_us;
        return false;
    }

    if (now_us - w->hold_since_us >= WRIST_WAKE_HOLD_US) {
        w->armed = false;
        w->holding = false;
        w->cooldown_until_us = now_us + WRIST_WAKE_COOLDOWN_US;
        return true;
    }
    return false;
}
