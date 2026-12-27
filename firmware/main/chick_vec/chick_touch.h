#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_SCREEN_W           410
#define CHICK_SCREEN_H           502
#define CHICK_EDGE_GUARD_PX      16
#define CHICK_DEBOUNCE_MIN_MS    40u
#define CHICK_LONG_PRESS_MS      800u
#define CHICK_MULTITAP_WINDOW_MS 1500u
#define CHICK_MULTITAP_COUNT     4u
#define CHICK_MOVE_CANCEL_PX     28
#define CHICK_TOP_CLOCK_ZONE_Y   201  /* top status/clock/date overlay bottom; empty taps here never call */

typedef enum {
    CHICK_GESTURE_NONE = 0,
    CHICK_GESTURE_TAP_CHICK,
    CHICK_GESTURE_MULTI_TAP_ANGRY,
    CHICK_GESTURE_LONG_PRESS_START,
    CHICK_GESTURE_LONG_PRESS_END,
    CHICK_GESTURE_TAP_EMPTY,
} chick_gesture_type_t;

typedef struct {
    chick_gesture_type_t type;
    int16_t x;
    int16_t y;
} chick_gesture_event_t;

typedef struct {
    int16_t x1, y1, x2, y2;
} chick_rect_t;

typedef struct {
    bool     pressed;
    bool     ignored_edge;
    bool     on_chick;
    bool     long_press_fired;
    bool     moved_too_far;
    int16_t  down_x;
    int16_t  down_y;
    uint32_t down_ms;

    /* Ring buffer of recent chick tap timestamps for >=4 in 1.5s detection */
    uint32_t tap_times[8];
    uint8_t  tap_count;
    bool     blocked;
    bool     ignore_until_release;
} chick_touch_t;

void chick_touch_init(chick_touch_t *tc);

/* Feed current pointer state at now_ms with chick's active hit rect.
 * Returns a gesture event (type == CHICK_GESTURE_NONE if none). */
chick_gesture_event_t chick_touch_update(chick_touch_t *tc, bool is_pressed,
                                         int16_t x, int16_t y, uint32_t now_ms,
                                         const chick_rect_t *chick_hit_box);

/* While the settings page is open every touch is ignored (no gesture is emitted). */
void chick_touch_set_blocked(chick_touch_t *tc, bool blocked);

#ifdef __cplusplus
}
#endif
