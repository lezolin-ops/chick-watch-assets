#pragma once
/* Day Coop food bowl (3-tap fill, 3-meal consumption) & hungry self-forage
 * transition to meadow. Pure C, zero LVGL dependency for host unit testing. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_FEED_MAX_LEVEL          3u
#define CHICK_FEED_MAX_PARTICLES      8u
#define CHICK_FEED_BOWL_X             255
#define CHICK_FEED_BOWL_Y             256
#define CHICK_FEED_BOWL_HIT_R         54
#define CHICK_FEED_EAT_X              205.0f
#define CHICK_FEED_EXIT_X             370.0f
#define CHICK_FEED_WALK_PX_S          76.0f
#define CHICK_FEED_HUNGER_INTERVAL_MS 1800000u /* 30 min default hunger cycle */
#define CHICK_FEED_SATIETY_MS         180000u  /* 3 min satiety after eating */
#define CHICK_FEED_TRANSITION_MS      360u     /* daylight soft veil half-fade */

typedef enum {
    CHICK_WORLD_MEADOW = 0,
    CHICK_WORLD_COOP_DAY,
    CHICK_WORLD_COOP_NIGHT,
} chick_world_scene_t;

typedef enum {
    CHICK_FEED_IDLE = 0,
    CHICK_FEED_WALK_TO_BOWL,
    CHICK_FEED_EATING,
    CHICK_FEED_HAPPY_FULL,
    CHICK_FEED_CHECK_EMPTY,
    CHICK_FEED_LEAVE_FOR_MEADOW,
} chick_feed_phase_t;

typedef enum {
    CHICK_FEED_EV_NONE = 0,
    CHICK_FEED_EV_ADDED_FOOD,
    CHICK_FEED_EV_START_EAT,
    CHICK_FEED_EV_ATE_ONE,
    CHICK_FEED_EV_HAPPY_NO_EAT,
    CHICK_FEED_EV_EMPTY_LOOK,
    CHICK_FEED_EV_SWITCH_TO_MEADOW_FORAGE,
} chick_feed_event_t;

typedef struct {
    float x, y;
    float vx, vy;
    uint16_t age_ms;
    uint16_t life_ms;
} chick_feed_grain_t;

typedef struct {
    chick_world_scene_t scene;
    chick_feed_phase_t phase;
    uint8_t food_level;        /* 0 (empty) .. 3 (full), single source of truth */
    uint8_t last_meal_slot;    /* 0 none, 1 breakfast, 2 lunch, 3 dinner (prevents re-enter in same meal) */
    bool hungry;
    float pet_x;
    uint32_t last_eat_ms;
    uint32_t next_hungry_ms;
    uint32_t phase_ms;
    uint32_t rng;
    chick_feed_grain_t grains[CHICK_FEED_MAX_PARTICLES];
    uint8_t grain_count;
} chick_feed_t;

/* Three daytime meal windows: 07:00-08:00 (1), 12:00-13:00 (2), 18:00-19:00 (3). */
static inline uint8_t chick_feed_meal_slot(int minute)
{
    if (minute >= 420 && minute < 480) return 1u;
    if (minute >= 720 && minute < 780) return 2u;
    if (minute >= 1080 && minute < 1140) return 3u;
    return 0u;
}

/* Returns true once per meal window when entering a new meal slot; resets outside meal windows. */
static inline bool chick_feed_should_auto_enter(chick_feed_t *f, int minute)
{
    uint8_t slot = chick_feed_meal_slot(minute);
    if (slot == 0u) {
        f->last_meal_slot = 0u;
        return false;
    }
    if (slot != f->last_meal_slot) {
        f->last_meal_slot = slot;
        return true;
    }
    return false;
}

static inline uint32_t chick_feed_rand(chick_feed_t *f)
{
    uint32_t x = f->rng ? f->rng : 0xA341316Cu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    f->rng = x;
    return x;
}

static inline void chick_feed_init(chick_feed_t *f, uint32_t now_ms, uint32_t seed)
{
    memset(f, 0, sizeof(*f));
    f->scene = CHICK_WORLD_COOP_DAY;
    f->phase = CHICK_FEED_IDLE;
    f->food_level = 0;
    f->hungry = false;
    f->pet_x = 175.0f;
    f->last_eat_ms = now_ms;
    f->next_hungry_ms = now_ms + CHICK_FEED_HUNGER_INTERVAL_MS;
    f->rng = seed ? seed : 0xF00DB00Lu;
}

static inline bool chick_feed_hit_bowl(int16_t x, int16_t y)
{
    int dx = (int)x - CHICK_FEED_BOWL_X;
    int dy = (int)y - CHICK_FEED_BOWL_Y;
    return (dx * dx + dy * dy) <= (CHICK_FEED_BOWL_HIT_R * CHICK_FEED_BOWL_HIT_R);
}

static inline void chick_feed_spawn_grains(chick_feed_t *f)
{
    f->grain_count = 6u;
    for (uint8_t i = 0; i < f->grain_count; ++i) {
        float spread = ((float)(chick_feed_rand(f) % 44u) - 22.0f);
        f->grains[i].x = (float)CHICK_FEED_BOWL_X + spread;
        f->grains[i].y = (float)CHICK_FEED_BOWL_Y - 46.0f - (float)(i * 6u);
        f->grains[i].vx = spread * 0.4f;
        f->grains[i].vy = 35.0f + (float)(chick_feed_rand(f) % 30u);
        f->grains[i].age_ms = 0;
        f->grains[i].life_ms = 420u + (uint16_t)(i * 35u);
    }
}

static inline bool chick_feed_is_satiated(const chick_feed_t *f, uint32_t now_ms)
{
    return !f->hungry && (now_ms - f->last_eat_ms) < CHICK_FEED_SATIETY_MS;
}

/* Tap the bowl in CHICK_WORLD_COOP_DAY: each tap adds +1/3 up to 3/3. */
static inline bool chick_feed_on_tap(chick_feed_t *f, int16_t x, int16_t y, uint32_t now_ms,
                                     chick_feed_event_t *out_ev)
{
    if (out_ev) *out_ev = CHICK_FEED_EV_NONE;
    if (f->scene != CHICK_WORLD_COOP_DAY || !chick_feed_hit_bowl(x, y)) return false;

    if (f->food_level < CHICK_FEED_MAX_LEVEL) {
        f->food_level++;
        chick_feed_spawn_grains(f);
        if (f->hungry && (f->phase == CHICK_FEED_IDLE || f->phase == CHICK_FEED_CHECK_EMPTY)) {
            f->phase = CHICK_FEED_WALK_TO_BOWL;
            f->phase_ms = 0;
        } else if (f->phase == CHICK_FEED_IDLE && chick_feed_is_satiated(f, now_ms)) {
            f->phase = CHICK_FEED_HAPPY_FULL;
            f->phase_ms = 0;
            if (out_ev) *out_ev = CHICK_FEED_EV_HAPPY_NO_EAT;
            return true;
        }
        if (out_ev) *out_ev = CHICK_FEED_EV_ADDED_FOOD;
        return true;
    }

    /* Bowl already full: cheerful acknowledgement if idle. */
    if (f->phase == CHICK_FEED_IDLE) {
        if (f->hungry) {
            f->phase = CHICK_FEED_WALK_TO_BOWL;
            f->phase_ms = 0;
            if (out_ev) *out_ev = CHICK_FEED_EV_START_EAT;
        } else {
            f->phase = CHICK_FEED_HAPPY_FULL;
            f->phase_ms = 0;
            if (out_ev) *out_ev = CHICK_FEED_EV_HAPPY_NO_EAT;
        }
    }
    return true;
}

static inline void chick_feed_trigger_hungry(chick_feed_t *f, uint32_t now_ms)
{
    f->hungry = true;
    f->next_hungry_ms = now_ms;
}

static inline void chick_feed_enter_coop_day(chick_feed_t *f, uint32_t now_ms)
{
    f->scene = CHICK_WORLD_COOP_DAY;
    f->phase = CHICK_FEED_IDLE;
    f->phase_ms = 0;
    f->pet_x = 175.0f;
    (void)now_ms;
}

static inline chick_feed_event_t chick_feed_tick(chick_feed_t *f, uint32_t dt_ms, uint32_t now_ms,
                                                 bool anim_finished)
{
    /* Update falling grain particles */
    float dt_s = (float)dt_ms * 0.001f;
    uint8_t alive = 0;
    for (uint8_t i = 0; i < f->grain_count; ++i) {
        chick_feed_grain_t g = f->grains[i];
        g.age_ms = (uint16_t)(g.age_ms + dt_ms);
        if (g.age_ms >= g.life_ms) continue;
        g.vy += 260.0f * dt_s;
        g.x += g.vx * dt_s;
        g.y += g.vy * dt_s;
        if (g.y > (float)CHICK_FEED_BOWL_Y - 4.0f) g.y = (float)CHICK_FEED_BOWL_Y - 4.0f;
        f->grains[alive++] = g;
    }
    f->grain_count = alive;

    if (f->scene != CHICK_WORLD_COOP_DAY) return CHICK_FEED_EV_NONE;

    if (!f->hungry && (int32_t)(now_ms - f->next_hungry_ms) >= 0) {
        f->hungry = true;
    }

    f->phase_ms += dt_ms;

    switch (f->phase) {
    case CHICK_FEED_IDLE:
        if (f->hungry) {
            if (f->food_level > 0) {
                f->phase = CHICK_FEED_WALK_TO_BOWL;
                f->phase_ms = 0;
                return CHICK_FEED_EV_START_EAT;
            } else {
                f->phase = CHICK_FEED_CHECK_EMPTY;
                f->phase_ms = 0;
                return CHICK_FEED_EV_EMPTY_LOOK;
            }
        }
        break;

    case CHICK_FEED_WALK_TO_BOWL: {
        float dx = CHICK_FEED_EAT_X - f->pet_x;
        float step = CHICK_FEED_WALK_PX_S * dt_s;
        if (fabsf(dx) <= step + 1.0f) {
            f->pet_x = CHICK_FEED_EAT_X;
            f->phase = CHICK_FEED_EATING;
            f->phase_ms = 0;
            return CHICK_FEED_EV_START_EAT;
        }
        f->pet_x += (dx > 0.0f ? step : -step);
        break;
    }

    case CHICK_FEED_EATING:
        if (anim_finished || f->phase_ms >= 1800u) {
            if (f->food_level > 0) f->food_level--;
            f->hungry = false;
            f->last_eat_ms = now_ms;
            f->next_hungry_ms = now_ms + CHICK_FEED_HUNGER_INTERVAL_MS;
            f->phase = CHICK_FEED_HAPPY_FULL;
            f->phase_ms = 0;
            return CHICK_FEED_EV_ATE_ONE;
        }
        break;

    case CHICK_FEED_HAPPY_FULL:
        if (anim_finished || f->phase_ms >= 1200u) {
            f->phase = CHICK_FEED_IDLE;
            f->phase_ms = 0;
        }
        break;

    case CHICK_FEED_CHECK_EMPTY:
        /* If user adds food while chick is checking empty bowl, chick_feed_on_tap already switched to WALK_TO_BOWL. */
        if (anim_finished || f->phase_ms >= 1100u) {
            f->phase = CHICK_FEED_LEAVE_FOR_MEADOW;
            f->phase_ms = 0;
        }
        break;

    case CHICK_FEED_LEAVE_FOR_MEADOW:
        f->pet_x += CHICK_FEED_WALK_PX_S * 1.15f * dt_s;
        if (f->pet_x >= CHICK_FEED_EXIT_X) {
            f->scene = CHICK_WORLD_MEADOW;
            f->phase = CHICK_FEED_IDLE;
            f->phase_ms = 0;
            /* Chick will forage in meadow; reset hunger cycle after self-forage. */
            f->hungry = false;
            f->last_eat_ms = now_ms;
            f->next_hungry_ms = now_ms + CHICK_FEED_HUNGER_INTERVAL_MS;
            return CHICK_FEED_EV_SWITCH_TO_MEADOW_FORAGE;
        }
        break;
    }

    return CHICK_FEED_EV_NONE;
}

#ifdef __cplusplus
}
#endif
