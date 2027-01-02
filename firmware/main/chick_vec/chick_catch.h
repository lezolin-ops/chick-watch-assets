#pragma once
/* Butterfly (day) / Firefly (night) catching mini-game logic.
 * Pure C, no LVGL dependency so host unit tests can exercise every state. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "chick_fsm.h"
#include "chick_weather.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_CATCH_MAX_COMBO     5u
#define CHICK_CATCH_MAX_MISSES    2u
#define CHICK_CATCH_MAX_PARTICLES 24u
#define CHICK_CATCH_IDLE_MIN_MS   35000u
#define CHICK_CATCH_IDLE_MAX_MS   70000u
#define CHICK_CATCH_FLY_TIMEOUT   14000u
#define CHICK_CATCH_POUNCE_MS     420u
#define CHICK_CATCH_APEX_MS       175u
#define CHICK_CATCH_HITSTOP_MS    70u
#define CHICK_CATCH_HIT_MS        900u
#define CHICK_CATCH_MISS_MS       820u
#define CHICK_CATCH_CELEBRATE_MS  1650u
#define CHICK_CATCH_DBL_TAP_MS    450u
#define CHICK_CATCH_DBL_TAP_PX    48
#define CHICK_CATCH_BEE_MS        3800u
#define CHICK_CATCH_FEINT_MIN_MS  1600u
#define CHICK_CATCH_FEINT_MAX_MS  2400u
#define CHICK_CATCH_FEINT_MS      320u
#define CHICK_CATCH_HESITATE_MS   120u
#define CHICK_CATCH_TAP_DIR_PX    18.0f
#define CHICK_CATCH_PERFECT_D     0.48f
#define CHICK_CATCH_GOLDEN_PCT    15u
#define CHICK_CATCH_BEE_PCT       20u

/* Safe flight band inside the 410x502 rounded watch display: below top clock (y=201)
 * and above the chick's face so the bug never obscures the eyes/forehead. */
#define CHICK_CATCH_X_MIN 76.0f
#define CHICK_CATCH_X_MAX 334.0f
#define CHICK_CATCH_Y_MIN 216.0f
#define CHICK_CATCH_Y_MAX 294.0f

typedef enum {
    CHICK_CATCH_IDLE = 0,
    CHICK_CATCH_FLYING,
    CHICK_CATCH_POUNCE,
    CHICK_CATCH_HIT,
    CHICK_CATCH_MISS,
    CHICK_CATCH_CELEBRATE,
} chick_catch_phase_t;

typedef enum {
    CHICK_CATCH_EV_NONE = 0,
    CHICK_CATCH_EV_POUNCE,
    CHICK_CATCH_EV_HIT,
    CHICK_CATCH_EV_MISS,
    CHICK_CATCH_EV_CELEBRATE,
    CHICK_CATCH_EV_STUNG,
    CHICK_CATCH_EV_END,
} chick_catch_event_t;

typedef enum {
    BUG_NORMAL = 0,
    BUG_GOLDEN,
    BUG_BEE,
} chick_catch_bug_kind_t;

typedef enum {
    CHICK_CATCH_GRADE_NONE = 0,
    CHICK_CATCH_GRADE_GOOD,
    CHICK_CATCH_GRADE_PERFECT,
} chick_catch_grade_t;

typedef struct {
    float x, y;
    float vx, vy;
    uint32_t color;
    uint16_t age_ms;
    uint16_t life_ms;
    uint8_t size;
    uint8_t star;          /* 1 = gold-white perfect spark */
} chick_catch_particle_t;

typedef struct {
    chick_catch_phase_t phase;
    bool engaged;          /* true once user has pounced at least once in this round */
    bool firefly;          /* true at night or deep dusk; false for daytime butterfly */
    bool pounce_will_hit;  /* resolved at apex (175ms), not at tap */
    bool facing_left;      /* direction chick should face during pounce / aim */
    bool bug_visible;
    bool in_sweet_spot;    /* visual hint only: bug currently inside the tight catch window */
    bool apex_resolved;
    bool pending_burst;
    bool stung;
    bool last_was_bee;
    bool force_next_normal;

    chick_catch_bug_kind_t bug_kind;
    chick_catch_grade_t last_grade;

    uint8_t combo;         /* 0..CHICK_CATCH_MAX_COMBO */
    uint8_t misses;        /* 0..CHICK_CATCH_MAX_MISSES */
    uint8_t color_idx;     /* butterfly wing palette variant */
    uint16_t score;

    float bug_x, bug_y;
    float bug_vx, bug_vy;  /* used for miss-flee motion */
    float orbit_cx, orbit_cy;
    float orbit_rx, orbit_ry;
    float orbit_t;         /* trajectory phase in radians */
    float orbit_dir;       /* +1 / -1 orbit winding */
    float wing_phase;      /* wing flap / firefly glow phase */
    float jump_offset_y;   /* upward offset in px (slightly negative during crouch anticipation) */
    float pounce_dx;       /* slight horizontal lunge toward target during pounce */
    float burst_x, burst_y;
    uint8_t bug_opa;       /* 0..255 */

    uint32_t phase_ms;     /* elapsed ms in current phase */
    uint32_t next_spawn_ms;/* absolute timestamp for next spontaneous spawn */
    uint32_t badge_ms;     /* remaining ms to display combo star badge */
    uint32_t rng;
    uint16_t hitstop_ms;
    uint16_t feint_wait_ms;
    uint16_t feint_ms;
    uint16_t hesitate_ms;
    uint8_t feint_kind;    /* 0 none, 1 dash, 2 pause-reverse */

    /* Double-tap empty meadow detection for manual spawn */
    uint32_t last_tap_ms;
    int16_t last_tap_x, last_tap_y;

    chick_catch_particle_t particles[CHICK_CATCH_MAX_PARTICLES];
    uint8_t particle_count;
} chick_catch_t;

static inline uint32_t chick_catch_rand(chick_catch_t *c)
{
    uint32_t x = c->rng ? c->rng : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    c->rng = x;
    return x;
}

static inline float chick_catch_clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline void chick_catch_schedule_next(chick_catch_t *c, uint32_t now_ms)
{
    uint32_t span = CHICK_CATCH_IDLE_MAX_MS - CHICK_CATCH_IDLE_MIN_MS;
    c->next_spawn_ms = now_ms + CHICK_CATCH_IDLE_MIN_MS + (chick_catch_rand(c) % (span + 1u));
}

static inline void chick_catch_init(chick_catch_t *c, uint32_t now_ms, uint32_t seed)
{
    memset(c, 0, sizeof(*c));
    c->rng = seed ? seed : 0x51A7BEEFu;
    c->phase = CHICK_CATCH_IDLE;
    c->orbit_dir = 1.0f;
    chick_catch_schedule_next(c, now_ms);
}

static inline void chick_catch_cancel(chick_catch_t *c, uint32_t now_ms)
{
    c->phase = CHICK_CATCH_IDLE;
    c->engaged = false;
    c->bug_visible = false;
    c->in_sweet_spot = false;
    c->combo = 0;
    c->misses = 0;
    c->score = 0;
    c->jump_offset_y = 0.0f;
    c->pounce_dx = 0.0f;
    c->bug_opa = 0;
    c->badge_ms = 0;
    c->particle_count = 0;
    c->phase_ms = 0;
    c->hitstop_ms = 0;
    c->feint_ms = 0;
    c->hesitate_ms = 0;
    c->feint_kind = 0;
    c->apex_resolved = false;
    c->pending_burst = false;
    c->stung = false;
    c->pounce_will_hit = false;
    c->last_grade = CHICK_CATCH_GRADE_NONE;
    c->bug_kind = BUG_NORMAL;
    chick_catch_schedule_next(c, now_ms);
}

static inline bool chick_catch_is_visible(const chick_catch_t *c)
{
    return c->phase != CHICK_CATCH_IDLE || c->particle_count > 0 || c->badge_ms > 0;
}

static inline bool chick_catch_is_active(const chick_catch_t *c)
{
    return c->phase != CHICK_CATCH_IDLE;
}

static inline void chick_catch_shift_time(chick_catch_t *c, uint32_t dt_ms)
{
    if (c->next_spawn_ms) c->next_spawn_ms += dt_ms;
    if (c->last_tap_ms) c->last_tap_ms += dt_ms;
}

static inline float chick_catch_target_y(int16_t ground_y, float scale)
{
    return chick_catch_clampf((float)ground_y - 178.0f * scale, CHICK_CATCH_Y_MIN + 14.0f, CHICK_CATCH_Y_MAX - 10.0f);
}

static inline void chick_catch_hit_radii(uint8_t combo, float scale, float *rx_out, float *ry_out)
{
    float rx = (42.0f - (float)combo * 2.0f) * (0.76f + 0.24f * scale);
    float ry = (30.0f - (float)combo * 1.0f) * (0.76f + 0.24f * scale);
    if (rx < 32.0f) rx = 32.0f;
    if (ry < 22.0f) ry = 22.0f;
    if (rx_out) *rx_out = rx;
    if (ry_out) *ry_out = ry;
}

static inline float chick_catch_lunge_x(float pet_x, bool facing_left, float scale)
{
    float dir = facing_left ? -1.0f : 1.0f;
    return pet_x + dir * (14.0f * scale);
}

static inline float chick_catch_hit_distance(const chick_catch_t *c, float pet_x, int16_t ground_y,
                                             float scale, bool facing_left)
{
    float rx, ry;
    chick_catch_hit_radii(c->combo, scale, &rx, &ry);
    float dx = c->bug_x - chick_catch_lunge_x(pet_x, facing_left, scale);
    float dy = c->bug_y - chick_catch_target_y(ground_y, scale);
    float nx = dx / rx;
    float ny = dy / ry;
    return sqrtf(nx * nx + ny * ny);
}

static inline chick_catch_grade_t chick_catch_grade_hit(float d)
{
    if (d <= CHICK_CATCH_PERFECT_D) return CHICK_CATCH_GRADE_PERFECT;
    if (d <= 1.0f) return CHICK_CATCH_GRADE_GOOD;
    return CHICK_CATCH_GRADE_NONE;
}

static inline void chick_catch_burst(chick_catch_t *c, float x, float y, uint8_t count,
                                     bool golden, bool perfect)
{
    static const uint32_t day_colors[5] = { 0xffe46b, 0xff9ec4, 0x8ce8ff, 0xffb35c, 0xc8f57a };
    static const uint32_t night_colors[5] = { 0xfff49c, 0xc7ff7a, 0x9ef8d8, 0xffe066, 0xe8ffb5 };
    static const uint32_t gold_colors[5] = { 0xfff4c2, 0xffe066, 0xfffbe8, 0xffd24a, 0xffffff };
    const uint32_t *pal = perfect || golden ? gold_colors : (c->firefly ? night_colors : day_colors);
    if (count > CHICK_CATCH_MAX_PARTICLES) count = CHICK_CATCH_MAX_PARTICLES;
    c->particle_count = count;
    for (uint8_t i = 0; i < count; ++i) {
        float angle = (6.2831853f * (float)i) / (float)count + ((float)(chick_catch_rand(c) % 100u) - 50.0f) * 0.004f;
        float spd = (perfect ? 78.0f : (golden ? 68.0f : 52.0f)) + (float)(chick_catch_rand(c) % 45u);
        c->particles[i].x = x;
        c->particles[i].y = y;
        c->particles[i].vx = cosf(angle) * spd;
        c->particles[i].vy = sinf(angle) * spd - (perfect ? 50.0f : 28.0f);
        c->particles[i].color = pal[(i + chick_catch_rand(c)) % 5u];
        c->particles[i].age_ms = 0;
        c->particles[i].life_ms = (uint16_t)((perfect ? 980u : (golden ? 820u : 620u)) + (chick_catch_rand(c) % 240u));
        c->particles[i].size = (uint8_t)(perfect ? (4u + (i % 3u)) : (golden ? (4u + (i % 2u)) : (3u + (i % 2u))));
        c->particles[i].star = perfect ? 1u : 0u;
    }
}

static inline bool chick_catch_eval_sweet_spot(const chick_catch_t *c, float pet_x, int16_t ground_y, float scale)
{
    bool face_left = c->bug_x < pet_x;
    return chick_catch_hit_distance(c, pet_x, ground_y, scale, face_left) <= 1.0f;
}

static inline float chick_catch_orbit_speed(const chick_catch_t *c)
{
    float speed = 1.65f + (float)c->combo * 0.30f;
    if (c->firefly) speed *= 0.92f;
    if (c->bug_kind == BUG_GOLDEN) speed *= 1.38f;
    if (c->feint_kind == 1u && c->feint_ms > 0) speed *= 1.75f;
    return speed;
}

static inline void chick_catch_advance_orbit(chick_catch_t *c, float dt_s, float pet_x)
{
    if (c->hesitate_ms > 0) {
        c->bug_vx = 0.0f;
        c->bug_vy = 0.0f;
        return;
    }
    float speed = chick_catch_orbit_speed(c);
    c->orbit_t += dt_s * speed * c->orbit_dir;

    float drift_x = 12.0f * sinf(c->orbit_t * 0.63f + 0.7f);
    float drift_y = 7.0f * cosf(c->orbit_t * 0.85f);
    float prev_bx = c->bug_x, prev_by = c->bug_y;
    c->bug_x = chick_catch_clampf(c->orbit_cx + sinf(c->orbit_t) * c->orbit_rx + drift_x,
                                  CHICK_CATCH_X_MIN, CHICK_CATCH_X_MAX);
    c->bug_y = chick_catch_clampf(c->orbit_cy + sinf(c->orbit_t * 2.0f) * c->orbit_ry + drift_y,
                                  CHICK_CATCH_Y_MIN, CHICK_CATCH_Y_MAX);
    if (dt_s > 0.001f) {
        c->bug_vx = (c->bug_x - prev_bx) / dt_s;
        c->bug_vy = (c->bug_y - prev_by) / dt_s;
    }
    if (c->phase == CHICK_CATCH_FLYING) c->facing_left = (c->bug_x < pet_x);
}

static inline void chick_catch_schedule_feint(chick_catch_t *c)
{
    uint32_t span = CHICK_CATCH_FEINT_MAX_MS - CHICK_CATCH_FEINT_MIN_MS;
    c->feint_wait_ms = (uint16_t)(CHICK_CATCH_FEINT_MIN_MS + (chick_catch_rand(c) % (span + 1u)));
    c->feint_ms = 0;
    c->hesitate_ms = 0;
    c->feint_kind = 0;
}

static inline void chick_catch_tick_feint(chick_catch_t *c, uint32_t dt_ms)
{
    if (c->combo < 2u) {
        c->feint_kind = 0;
        c->feint_ms = 0;
        c->hesitate_ms = 0;
        return;
    }
    if (c->feint_ms > 0) {
        if (c->hesitate_ms > 0) {
            if (c->hesitate_ms > dt_ms) c->hesitate_ms = (uint16_t)(c->hesitate_ms - dt_ms);
            else {
                c->hesitate_ms = 0;
                c->orbit_dir = -c->orbit_dir;
            }
        }
        if (c->feint_ms > dt_ms) c->feint_ms = (uint16_t)(c->feint_ms - dt_ms);
        else {
            c->feint_ms = 0;
            c->feint_kind = 0;
            chick_catch_schedule_feint(c);
        }
        return;
    }
    if (c->feint_wait_ms > dt_ms) {
        c->feint_wait_ms = (uint16_t)(c->feint_wait_ms - dt_ms);
        return;
    }
    c->feint_wait_ms = 0;
    c->feint_ms = CHICK_CATCH_FEINT_MS;
    if ((chick_catch_rand(c) % 100u) < 60u) {
        c->feint_kind = 1u; /* dash */
        c->hesitate_ms = 0;
    } else {
        c->feint_kind = 2u; /* hesitate then reverse */
        c->hesitate_ms = CHICK_CATCH_HESITATE_MS;
    }
}

static inline void chick_catch_pick_kind(chick_catch_t *c)
{
    c->bug_kind = BUG_NORMAL;
    if (c->force_next_normal || c->combo == 0u) {
        c->force_next_normal = false;
        c->last_was_bee = false;
        return;
    }
    uint32_t roll = chick_catch_rand(c) % 100u;
    if (roll < CHICK_CATCH_GOLDEN_PCT) {
        c->bug_kind = BUG_GOLDEN;
        c->last_was_bee = false;
    } else if (roll < (CHICK_CATCH_GOLDEN_PCT + CHICK_CATCH_BEE_PCT) && !c->last_was_bee) {
        c->bug_kind = BUG_BEE;
        c->last_was_bee = true;
    } else {
        c->bug_kind = BUG_NORMAL;
        c->last_was_bee = false;
    }
}

static inline void chick_catch_setup_bug(chick_catch_t *c, float pet_x, int16_t ground_y, float scale, bool firefly)
{
    c->firefly = firefly;
    c->phase = CHICK_CATCH_FLYING;
    c->phase_ms = 0;
    c->bug_visible = true;
    c->bug_opa = 0;
    c->jump_offset_y = 0.0f;
    c->pounce_dx = 0.0f;
    c->hitstop_ms = 0;
    c->apex_resolved = false;
    c->pending_burst = false;
    c->stung = false;
    c->pounce_will_hit = false;
    c->last_grade = CHICK_CATCH_GRADE_NONE;
    c->color_idx = (uint8_t)(chick_catch_rand(c) % 3u);
    chick_catch_pick_kind(c);

    /* Center the flight arc in the open air band above the chick's head (never over the face). */
    float base_y = chick_catch_clampf((float)ground_y - 184.0f * scale, CHICK_CATCH_Y_MIN + 26.0f, CHICK_CATCH_Y_MAX - 24.0f);
    c->orbit_cx = chick_catch_clampf(pet_x, 134.0f, 276.0f);
    c->orbit_cy = base_y;
    c->orbit_rx = 84.0f + (float)(chick_catch_rand(c) % 24u);
    c->orbit_ry = 20.0f + (float)(chick_catch_rand(c) % 10u);
    if (c->orbit_cx - c->orbit_rx < CHICK_CATCH_X_MIN) c->orbit_rx = c->orbit_cx - CHICK_CATCH_X_MIN;
    if (c->orbit_cx + c->orbit_rx > CHICK_CATCH_X_MAX) c->orbit_rx = CHICK_CATCH_X_MAX - c->orbit_cx;
    if (c->orbit_cy - c->orbit_ry < CHICK_CATCH_Y_MIN) c->orbit_ry = c->orbit_cy - CHICK_CATCH_Y_MIN;
    if (c->orbit_cy + c->orbit_ry > CHICK_CATCH_Y_MAX) c->orbit_ry = CHICK_CATCH_Y_MAX - c->orbit_cy;

    /* Start near the edge of the figure-8 so the bug glides in instead of popping on the chick's face. */
    c->orbit_dir = (chick_catch_rand(c) & 1u) ? 1.0f : -1.0f;
    c->orbit_t = 1.45f;
    c->bug_x = chick_catch_clampf(c->orbit_cx + sinf(c->orbit_t) * c->orbit_rx, CHICK_CATCH_X_MIN, CHICK_CATCH_X_MAX);
    c->bug_y = chick_catch_clampf(c->orbit_cy + sinf(c->orbit_t * 2.0f) * c->orbit_ry, CHICK_CATCH_Y_MIN, CHICK_CATCH_Y_MAX);
    c->facing_left = c->bug_x < pet_x;
    c->in_sweet_spot = chick_catch_eval_sweet_spot(c, pet_x, ground_y, scale);
    if (c->combo >= 2u) chick_catch_schedule_feint(c);
    else {
        c->feint_wait_ms = 0;
        c->feint_ms = 0;
        c->hesitate_ms = 0;
        c->feint_kind = 0;
    }
}

static inline bool chick_catch_spawn(chick_catch_t *c, float pet_x, int16_t ground_y, float scale,
                                     bool firefly, bool manual)
{
    if (c->phase != CHICK_CATCH_IDLE && !manual) return false;
    c->combo = 0;
    c->misses = 0;
    c->score = 0;
    c->engaged = manual;
    c->badge_ms = 0;
    c->particle_count = 0;
    c->last_was_bee = false;
    c->force_next_normal = false;
    chick_catch_setup_bug(c, pet_x, ground_y, scale, firefly);
    return true;
}

/* Returns true if this empty-meadow tap completes a double-tap and spawns the mini-game. */
static inline bool chick_catch_check_double_tap(chick_catch_t *c, int16_t x, int16_t y, uint32_t now_ms,
                                                float pet_x, int16_t ground_y, float scale,
                                                bool firefly, bool allow_spawn)
{
    if (!allow_spawn || c->phase != CHICK_CATCH_IDLE || y <= CHICK_TOP_CLOCK_ZONE_Y) {
        c->last_tap_ms = 0;
        return false;
    }
    if (c->last_tap_ms != 0 && (now_ms - c->last_tap_ms) <= CHICK_CATCH_DBL_TAP_MS) {
        int dx = (int)x - (int)c->last_tap_x;
        int dy = (int)y - (int)c->last_tap_y;
        if (dx * dx + dy * dy <= CHICK_CATCH_DBL_TAP_PX * CHICK_CATCH_DBL_TAP_PX) {
            c->last_tap_ms = 0;
            return chick_catch_spawn(c, pet_x, ground_y, scale, firefly, true);
        }
    }
    c->last_tap_ms = now_ms;
    c->last_tap_x = x;
    c->last_tap_y = y;
    return false;
}

/* Handle a tap while a bug is flying. Returns true if consumed as a pounce attempt. */
static inline bool chick_catch_on_tap(chick_catch_t *c, int16_t x, int16_t y,
                                      float pet_x, int16_t ground_y, float scale,
                                      chick_catch_event_t *ev_out)
{
    (void)ground_y;
    (void)scale;
    if (ev_out) *ev_out = CHICK_CATCH_EV_NONE;
    if (y <= CHICK_TOP_CLOCK_ZONE_Y) return false;

    /* Swallow extra taps during pounce/hit/miss/celebrate so they don't trigger unrelated walk/angry. */
    if (c->phase == CHICK_CATCH_POUNCE || c->phase == CHICK_CATCH_HIT ||
        c->phase == CHICK_CATCH_MISS || c->phase == CHICK_CATCH_CELEBRATE) {
        return true;
    }
    if (c->phase != CHICK_CATCH_FLYING) return false;

    c->engaged = true;
    if (fabsf((float)x - pet_x) >= CHICK_CATCH_TAP_DIR_PX) {
        c->facing_left = ((float)x < pet_x);
    } else {
        c->facing_left = (c->bug_x < pet_x);
    }
    c->pounce_will_hit = false;
    c->apex_resolved = false;
    c->pending_burst = false;
    c->stung = false;
    c->last_grade = CHICK_CATCH_GRADE_NONE;
    c->hitstop_ms = 0;
    c->phase = CHICK_CATCH_POUNCE;
    c->phase_ms = 0;
    c->jump_offset_y = 0.0f;
    if (ev_out) *ev_out = CHICK_CATCH_EV_POUNCE;
    return true;
}

static inline void chick_catch_apply_pounce_pose(chick_catch_t *c, bool night, float scale)
{
    float t = chick_catch_clampf((float)c->phase_ms / (float)CHICK_CATCH_POUNCE_MS, 0.0f, 1.0f);
    /* Anticipation dip (first 14%) -> springy parabolic leap -> soft settle.
     * Night jump stays <=12px so chick never crosses into top clock area (y <= 201). */
    float jump_h = night ? 12.0f : (38.0f * scale);
    float dir = c->facing_left ? -1.0f : 1.0f;
    if (t < 0.14f) {
        float u = t / 0.14f;
        c->jump_offset_y = -3.0f * sinf(u * 3.1415926f);
        c->pounce_dx = -dir * 2.5f * u;
    } else {
        float u = (t - 0.14f) / 0.86f;
        float arc = 4.0f * u * (1.0f - u);
        c->jump_offset_y = jump_h * arc;
        c->pounce_dx = dir * (night ? 6.0f : 14.0f * scale) * sinf(u * 3.1415926f);
    }
}

static inline chick_catch_event_t chick_catch_resolve_apex(chick_catch_t *c, float pet_x,
                                                           int16_t ground_y, float scale)
{
    c->apex_resolved = true;
    if (c->bug_kind == BUG_BEE) {
        c->stung = true;
        c->pounce_will_hit = false;
        c->last_grade = CHICK_CATCH_GRADE_NONE;
        c->combo = 0;
        c->misses++;
        c->bug_visible = false;
        c->bug_opa = 0;
        return CHICK_CATCH_EV_STUNG;
    }

    float d = chick_catch_hit_distance(c, pet_x, ground_y, scale, c->facing_left);
    chick_catch_grade_t grade = chick_catch_grade_hit(d);
    c->last_grade = grade;
    c->pounce_will_hit = (grade != CHICK_CATCH_GRADE_NONE);
    if (c->pounce_will_hit) {
        c->burst_x = c->bug_x;
        c->burst_y = c->bug_y;
        c->combo++;
        c->score = (uint16_t)(c->score + (c->bug_kind == BUG_GOLDEN ? 2u : 1u));
        c->badge_ms = 1200u;
        c->hitstop_ms = CHICK_CATCH_HITSTOP_MS;
        c->pending_burst = true;
        return CHICK_CATCH_EV_NONE;
    }

    /* Miss: bug darts away from the chick. */
    c->bug_vx = (c->bug_x >= pet_x ? 1.0f : -1.0f) * 145.0f;
    c->bug_vy = -58.0f;
    return CHICK_CATCH_EV_NONE;
}

static inline chick_catch_event_t chick_catch_tick(chick_catch_t *c, uint32_t dt_ms, uint32_t now_ms,
                                                   float pet_x, int16_t ground_y, float scale,
                                                   bool night, bool firefly, bool weather_allows,
                                                   bool chick_can_play)
{
    chick_catch_event_t ev = CHICK_CATCH_EV_NONE;
    float dt_s = (float)dt_ms * 0.001f;

    /* Update particles independently so bursts can finish fading even right after round ends. */
    uint8_t alive = 0;
    for (uint8_t i = 0; i < c->particle_count; ++i) {
        chick_catch_particle_t *p = &c->particles[i];
        p->age_ms = (uint16_t)(p->age_ms + dt_ms);
        if (p->age_ms >= p->life_ms) continue;
        p->x += p->vx * dt_s;
        p->y += p->vy * dt_s;
        p->vy += 95.0f * dt_s;
        p->vx *= 0.96f;
        if (alive != i) c->particles[alive] = *p;
        ++alive;
    }
    c->particle_count = alive;
    if (c->badge_ms > dt_ms) c->badge_ms -= dt_ms;
    else c->badge_ms = 0;

    if (!weather_allows || !chick_can_play) {
        if (c->phase != CHICK_CATCH_IDLE) {
            chick_catch_cancel(c, now_ms);
            return CHICK_CATCH_EV_END;
        }
        return CHICK_CATCH_EV_NONE;
    }

    if (c->phase == CHICK_CATCH_IDLE) {
        if ((int32_t)(now_ms - c->next_spawn_ms) >= 0) {
            chick_catch_spawn(c, pet_x, ground_y, scale, firefly, false);
        }
        return CHICK_CATCH_EV_NONE;
    }

    /* Hit-stop freezes chick displacement and bug motion; particles burst when it ends. */
    if (c->phase == CHICK_CATCH_POUNCE && c->hitstop_ms > 0) {
        if (c->hitstop_ms > dt_ms) {
            c->hitstop_ms = (uint16_t)(c->hitstop_ms - dt_ms);
            return CHICK_CATCH_EV_NONE;
        }
        c->hitstop_ms = 0;
        if (c->pending_burst) {
            uint8_t count = (c->last_grade == CHICK_CATCH_GRADE_PERFECT) ? 12u : 8u;
            bool golden = (c->bug_kind == BUG_GOLDEN);
            if (golden) count = (uint8_t)(count * 2u);
            if (c->combo >= CHICK_CATCH_MAX_COMBO && count < 14u) count = 14u;
            chick_catch_burst(c, c->burst_x, c->burst_y, count, golden,
                              c->last_grade == CHICK_CATCH_GRADE_PERFECT);
            c->bug_visible = false;
            c->bug_opa = 0;
            c->pending_burst = false;
        }
        return CHICK_CATCH_EV_NONE;
    }

    c->phase_ms += dt_ms;
    /* Keep butterfly <-> firefly form synced live if time crosses dusk/night while flying. */
    if (c->phase == CHICK_CATCH_FLYING) c->firefly = firefly;

    float flap = 20.0f;
    if (c->bug_kind == BUG_BEE) flap = 34.0f;
    else if (c->firefly) flap = 4.8f;
    c->wing_phase += dt_s * flap;

    switch (c->phase) {
    case CHICK_CATCH_FLYING: {
        uint32_t timeout = (c->bug_kind == BUG_BEE) ? CHICK_CATCH_BEE_MS : CHICK_CATCH_FLY_TIMEOUT;
        /* Fade in smoothly during first 350ms, fade out on timeout. */
        if (c->phase_ms < 350u) {
            c->bug_opa = (uint8_t)(c->phase_ms * 255u / 350u);
        } else if (c->phase_ms > timeout - 500u) {
            uint32_t rem = c->phase_ms >= timeout ? 0u : (timeout - c->phase_ms);
            c->bug_opa = (uint8_t)(rem * 255u / 500u);
        } else {
            c->bug_opa = 255u;
        }
        if (c->phase_ms >= timeout) {
            if (c->bug_kind == BUG_BEE) {
                /* Bee leaves safely: keep combo and spawn the next normal bug. */
                c->force_next_normal = true;
                chick_catch_setup_bug(c, pet_x, ground_y, scale, firefly);
                return CHICK_CATCH_EV_NONE;
            }
            chick_catch_cancel(c, now_ms);
            return CHICK_CATCH_EV_END;
        }

        chick_catch_tick_feint(c, dt_ms);
        chick_catch_advance_orbit(c, dt_s, pet_x);
        c->in_sweet_spot = chick_catch_eval_sweet_spot(c, pet_x, ground_y, scale);
        break;
    }

    case CHICK_CATCH_POUNCE: {
        chick_catch_apply_pounce_pose(c, night, scale);

        if (!c->apex_resolved) {
            /* Lead-time window: bug keeps flying its real orbit until the 175ms apex. */
            chick_catch_advance_orbit(c, dt_s, pet_x);
            if (c->phase_ms >= CHICK_CATCH_APEX_MS) {
                ev = chick_catch_resolve_apex(c, pet_x, ground_y, scale);
            }
        } else if (!c->pounce_will_hit && !c->stung) {
            float t = chick_catch_clampf((float)c->phase_ms / (float)CHICK_CATCH_POUNCE_MS, 0.0f, 1.0f);
            c->bug_x += c->bug_vx * dt_s;
            c->bug_y += c->bug_vy * dt_s;
            c->bug_opa = (uint8_t)(255.0f * (1.0f - t));
            if (c->bug_opa == 0) c->bug_visible = false;
        }

        if (c->phase_ms >= CHICK_CATCH_POUNCE_MS && c->hitstop_ms == 0 && !c->pending_burst) {
            c->jump_offset_y = 0.0f;
            c->pounce_dx = 0.0f;
            c->phase_ms = 0;
            if (c->stung) {
                c->bug_visible = false;
                c->phase = CHICK_CATCH_MISS;
                /* STUNG already emitted at apex; miss recovery still applies. */
            } else if (c->pounce_will_hit) {
                if (c->combo >= CHICK_CATCH_MAX_COMBO) {
                    c->phase = CHICK_CATCH_CELEBRATE;
                    c->badge_ms = CHICK_CATCH_CELEBRATE_MS;
                    ev = CHICK_CATCH_EV_CELEBRATE;
                } else {
                    c->phase = CHICK_CATCH_HIT;
                    ev = CHICK_CATCH_EV_HIT;
                }
            } else {
                c->misses++;
                c->combo = 0;
                c->bug_visible = false;
                c->phase = CHICK_CATCH_MISS;
                ev = CHICK_CATCH_EV_MISS;
            }
        }
        break;
    }

    case CHICK_CATCH_HIT:
        if (c->phase_ms >= CHICK_CATCH_HIT_MS) {
            chick_catch_setup_bug(c, pet_x, ground_y, scale, firefly);
        }
        break;

    case CHICK_CATCH_MISS:
        if (c->phase_ms >= CHICK_CATCH_MISS_MS) {
            if (c->misses >= CHICK_CATCH_MAX_MISSES) {
                chick_catch_cancel(c, now_ms);
                ev = CHICK_CATCH_EV_END;
            } else {
                chick_catch_setup_bug(c, pet_x, ground_y, scale, firefly);
            }
        }
        break;

    case CHICK_CATCH_CELEBRATE:
        if (c->phase_ms >= CHICK_CATCH_CELEBRATE_MS) {
            chick_catch_cancel(c, now_ms);
            ev = CHICK_CATCH_EV_END;
        }
        break;

    default:
        break;
    }

    return ev;
}

#ifdef __cplusplus
}
#endif
