#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "chick_assets_index.h"
#include "chick_touch.h"
#include "chick_weather.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_SAFE_X_MIN         130
#define CHICK_SAFE_X_MAX         280
#define CHICK_DEFAULT_X          205
#define CHICK_DEFAULT_GROUND_Y   446   /* meadow foreground */
#define CHICK_FAR_Y              340
#define CHICK_FAR_MARGIN         88
#define CHICK_NIGHT_GROUND_Y     412   /* night coop foot line (approved 405..420) */
#define CHICK_HIT_HALF_W         76    /* ~110 * 0.69 */
#define CHICK_HIT_UP_PX          186   /* ~270 * 0.69 */
#define CHICK_WALK_BASE_PX_S     68.0f
#define CHICK_TAP_REACT_HURRY_SPEED 1.15f  /* extra tap while TAP_REACT: keep clip, hurry up */
#define CHICK_IDLE_SPEED             0.8f
#define CHICK_IDLE_REST_MIN_MS       6000u
#define CHICK_IDLE_REST_MAX_MS       9000u
#define CHICK_NIGHT_WAKE_BUFFER_MS  2500u  /* idle_life grace after night surprise wake */
#define CHICK_NIGHT_X            245   /* night coop straw-nest centre */
#define CHICK_NIGHT_SAFE_X_MIN   195   /* night walk/clamp zone, clear of coop posts */
#define CHICK_NIGHT_SAFE_X_MAX   295
#define CHICK_NIGHT_CENTER_TOL   6     /* |x-245| <= 6: sit down directly */

typedef enum {
    CHICK_STATE_IDLE = 0,
    CHICK_STATE_TAP_REACT,
    CHICK_STATE_ANGRY,
    CHICK_STATE_SOOTHE_REACT,
    CHICK_STATE_SIT_DOWN,
    CHICK_STATE_SIT_LOOP,
    CHICK_STATE_SIT_UP,
    CHICK_STATE_CALL_WALK,
    CHICK_STATE_CALL_ARRIVE,
    CHICK_STATE_AUTO_WALK,
    CHICK_STATE_PECK,
    CHICK_STATE_ACTIVITY,
    CHICK_STATE_DOZE,
    CHICK_STATE_SURPRISE_WAKE,
    CHICK_STATE_NEST_WALK,   /* night: walking back to the straw centre x=245 before SIT_DOWN */
} chick_state_t;

/* Segment indices in the mirrored side-pose clips, see pack_peck.py. */
typedef enum {
    CHICK_LOOK = 1, CHICK_SCRATCH, CHICK_PREEN, CHICK_NOD, CHICK_FLUTTER
} chick_activity_t;

#define CHICK_SEG_TURN 6u
#define CHICK_SEG_PROFILE_REST 7u
#define CHICK_SEG_SHELTER 8u
#define CHICK_SEG_SHELTER_BLINK 9u

/* Interrupt priority (higher wins):
 * long-press soothe (5) > multi-tap angry (4) > tap chick (3) > tap empty call (2) > auto walk (1) > idle (0) */
typedef enum {
    CHICK_PRIO_IDLE        = 0,
    CHICK_PRIO_AUTO_WALK   = 1,
    CHICK_PRIO_TAP_EMPTY   = 2,
    CHICK_PRIO_TAP_CHICK   = 3,
    CHICK_PRIO_ANGRY       = 4,
    CHICK_PRIO_LONG_SOOTHE = 5,
} chick_prio_t;

typedef struct {
    bool            changed;
    chick_clip_id_t clip_id;
    uint16_t        seg_idx;
    float           speed;
    bool            loop;
    bool            speed_only;  /* true: do NOT restart clip; only chick_player_set_speed(speed) */
} chick_anim_cmd_t;

typedef struct {
    chick_state_t state;
    chick_prio_t  prio;

    float   pet_x;
    float   target_x;
    float pet_y, target_y;
    float walk_speed;
    bool facing_left, last_walk_pecked, profile_rest;
    bool forage, has_roamed;
    chick_weather_t weather;
    uint8_t shelter_opacity;
    bool weather_walk, visited_pool;
    chick_activity_t activity, last_activity;
    int16_t grain_x, grain_y;
    uint32_t look_ms;
    int16_t ground_y; /* rounded foot position */

    uint8_t energy;            /* 0..100 */
    uint8_t hour_of_day;       /* 0..23 */
    uint32_t last_interact_ms;
    uint32_t state_enter_ms;
    uint32_t next_auto_ms;
    uint32_t idle_rest_started_ms;
    uint32_t idle_rest_duration_ms; /* 0: idle clip playing; otherwise neutral hold */
    uint32_t sit_release_ms;
    bool     long_press_held;
    bool     sit_from_long_press;
    bool     sit_night_mode;
    bool     forced_sleep; /* explicit USB PET_SLEEP hold survives sunrise */
    bool     night_wake_buffer;        /* IDLE grace after night SURPRISE_WAKE / catch react */
    bool     catch_hold_awake;         /* preserve night wake grace when catch reaction finishes */
    uint32_t night_wake_buffer_ms;     /* time the grace period started */
    bool     was_night;                /* hour was night on the previous update */
    bool     nest_from_lp;             /* SIT_DOWN parameters saved while walking to the nest */
    bool     nest_night_mode;
    chick_prio_t nest_prio;

    /* Prevent playing the same tap-reaction clip 3 times in a row */
    chick_clip_id_t tap_hist[2];
    uint8_t         tap_hist_len;
    uint32_t        rng_state;

    /* Wardrobe clip-prevention flags (false when bare/fur-only) */
    bool            dressed_acc;       /* wearing hat or neckwear: skip 45-deg preen/look/profile_rest & slow turn */
    bool            dressed_neck;      /* wearing neckwear: substitute raised-wing shy with happy/proud */

    chick_anim_cmd_t pending_cmd;
} chick_fsm_t;

float chick_meadow_scale(int16_t y);
float chick_pose_scale(const chick_fsm_t *f);
int16_t chick_meadow_margin(int16_t y);
void chick_fsm_weather(chick_fsm_t *f, chick_weather_t weather, uint32_t now);
void chick_fsm_resume_day(chick_fsm_t *f, uint32_t now, uint32_t hidden_ms);
#ifndef ESP_PLATFORM
void chick_fsm_preview_activity(chick_fsm_t *f, uint32_t now, chick_activity_t activity);
#endif
bool chick_fsm_peck(chick_fsm_t *fsm, uint32_t now_ms);
void chick_fsm_init(chick_fsm_t *fsm, uint32_t now_ms, uint8_t hour_of_day, uint32_t seed);

/* Trigger wrist-wake behavior based on hour_of_day & time since last interaction. */
void chick_fsm_on_wake(chick_fsm_t *fsm, uint32_t now_ms, uint8_t hour_of_day, uint32_t idle_elapsed_sec);

/* Handle a classified touch gesture. */
void chick_fsm_on_gesture(chick_fsm_t *fsm, const chick_gesture_event_t *ev, uint32_t now_ms);

/* Tick FSM by dt_ms; anim_finished=true when current non-looping clip/segment ended. */
void chick_fsm_tick(chick_fsm_t *fsm, uint32_t dt_ms, uint32_t now_ms, bool anim_finished);

/* Consume pending animation command (clears changed flag). */
bool chick_fsm_take_anim_cmd(chick_fsm_t *fsm, chick_anim_cmd_t *out);

/* Compute current chick touch hit-box on 410x502 screen. */
chick_rect_t chick_fsm_get_hit_box(const chick_fsm_t *fsm);

/* Legacy USB PET_SLEEP / PET_WAKE mapping. */
void chick_fsm_force_sleep(chick_fsm_t *fsm, uint32_t now_ms);
void chick_fsm_force_wake(chick_fsm_t *fsm, uint32_t now_ms);
bool chick_fsm_is_sleeping(const chick_fsm_t *fsm);

/* Butterfly / firefly catch mini-game reaction hooks. */
typedef enum {
    CHICK_CATCH_ACT_POUNCE = 0,
    CHICK_CATCH_ACT_HIT,
    CHICK_CATCH_ACT_MISS,
    CHICK_CATCH_ACT_CELEBRATE,
    CHICK_CATCH_ACT_STUNG,
} chick_catch_act_t;
void chick_fsm_catch_react(chick_fsm_t *fsm, uint32_t now_ms, chick_catch_act_t act, bool facing_left);

#ifdef __cplusplus
}
#endif
