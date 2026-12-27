#include "chick_touch.h"
#include <stdlib.h>
#include <string.h>

void chick_touch_init(chick_touch_t *tc)
{
    if (tc) memset(tc, 0, sizeof(*tc));
}

static bool is_in_edge_guard(int16_t x, int16_t y)
{
    if (x < CHICK_EDGE_GUARD_PX || x >= CHICK_SCREEN_W - CHICK_EDGE_GUARD_PX ||
        y < CHICK_EDGE_GUARD_PX || y >= CHICK_SCREEN_H - CHICK_EDGE_GUARD_PX) return true;
    /* Reference 111px physical radius + 8px inset; do not respond in clipped corners. */
    if ((x < 111 || x > 299) && (y < 111 || y > 391)) {
        int dx = x - (x < 111 ? 111 : 299), dy = y - (y < 111 ? 111 : 391);
        return dx * dx + dy * dy > 103 * 103;
    }
    return false;
}

static bool point_in_rect(int16_t x, int16_t y, const chick_rect_t *r)
{
    if (!r) return false;
    return (x >= r->x1 && x <= r->x2 && y >= r->y1 && y <= r->y2);
}

static uint8_t record_chick_tap(chick_touch_t *tc, uint32_t now_ms)
{
    /* Prune taps older than CHICK_MULTITAP_WINDOW_MS */
    uint8_t kept = 0;
    for (uint8_t i = 0; i < tc->tap_count; ++i) {
        if (now_ms - tc->tap_times[i] <= CHICK_MULTITAP_WINDOW_MS) {
            tc->tap_times[kept++] = tc->tap_times[i];
        }
    }
    if (kept < 8u) {
        tc->tap_times[kept++] = now_ms;
    }
    tc->tap_count = kept;
    return kept;
}

void chick_touch_set_blocked(chick_touch_t *tc, bool blocked)
{
    if (!tc || tc->blocked == blocked) return;
    tc->blocked = blocked;
    if (blocked) {
        /* Drop any in-flight press and multi-tap streak. */
        tc->pressed = false;
        tc->long_press_fired = false;
        tc->moved_too_far = false;
        tc->tap_count = 0;
        tc->ignore_until_release = true;
    }
}

chick_gesture_event_t chick_touch_update(chick_touch_t *tc, bool is_pressed,
                                         int16_t x, int16_t y, uint32_t now_ms,
                                         const chick_rect_t *chick_hit_box)
{
    chick_gesture_event_t ev = { CHICK_GESTURE_NONE, x, y };
    if (!tc) return ev;
    if (tc->blocked) return ev;
    if (tc->ignore_until_release) {
        /* Swallow the tail of a press that began while blocked. */
        if (!is_pressed) tc->ignore_until_release = false;
        tc->pressed = false;
        return ev;
    }

    if (is_pressed && !tc->pressed) {
        /* Touch down */
        tc->pressed = true;
        tc->down_x = x;
        tc->down_y = y;
        tc->down_ms = now_ms;
        tc->long_press_fired = false;
        tc->moved_too_far = false;
        tc->ignored_edge = is_in_edge_guard(x, y);
        tc->on_chick = (!tc->ignored_edge) && point_in_rect(x, y, chick_hit_box);
        return ev;
    }

    if (is_pressed && tc->pressed) {
        /* Touch held */
        if (tc->ignored_edge) return ev;
        int dx = abs((int)x - (int)tc->down_x);
        int dy = abs((int)y - (int)tc->down_y);
        if (dx > CHICK_MOVE_CANCEL_PX || dy > CHICK_MOVE_CANCEL_PX) {
            tc->moved_too_far = true;
        }
        uint32_t held_ms = now_ms - tc->down_ms;
        if (tc->on_chick && !tc->long_press_fired && !tc->moved_too_far && held_ms >= CHICK_LONG_PRESS_MS) {
            tc->long_press_fired = true;
            tc->tap_count = 0; /* long-press cancels multi-tap streak */
            ev.type = CHICK_GESTURE_LONG_PRESS_START;
            ev.x = x;
            ev.y = y;
        }
        return ev;
    }

    if (!is_pressed && tc->pressed) {
        /* Touch up */
        tc->pressed = false;
        if (tc->ignored_edge) return ev;

        if (tc->long_press_fired) {
            tc->long_press_fired = false;
            ev.type = CHICK_GESTURE_LONG_PRESS_END;
            ev.x = tc->down_x;
            ev.y = tc->down_y;
            return ev;
        }

        if (tc->moved_too_far ||
            abs((int)x - (int)tc->down_x) > CHICK_MOVE_CANCEL_PX ||
            abs((int)y - (int)tc->down_y) > CHICK_MOVE_CANCEL_PX) {
            /* Drag/swipe gesture: never fire a tap on release. */
            return ev;
        }

        uint32_t dur_ms = now_ms - tc->down_ms;
        if (dur_ms < CHICK_DEBOUNCE_MIN_MS) {
            /* Accidental cuff/edge brush < 40ms -> ignore */
            return ev;
        }

        if (tc->on_chick) {
            uint8_t cnt = record_chick_tap(tc, now_ms);
            if (cnt >= CHICK_MULTITAP_COUNT) {
                tc->tap_count = 0;
                ev.type = CHICK_GESTURE_MULTI_TAP_ANGRY;
            } else {
                ev.type = CHICK_GESTURE_TAP_CHICK;
            }
            ev.x = tc->down_x;
            ev.y = tc->down_y;
        } else if (tc->down_y > CHICK_TOP_CLOCK_ZONE_Y) {
            /* Empty taps inside the top clock/date/status overlay do not call the chick. */
            ev.type = CHICK_GESTURE_TAP_EMPTY;
            ev.x = tc->down_x;
            ev.y = tc->down_y;
        }
        return ev;
    }

    return ev;
}
