#include "chick_fsm.h"
#include <math.h>
#include <string.h>

static uint32_t xorshift32(chick_fsm_t *fsm)
{
    uint32_t x = fsm->rng_state ? fsm->rng_state : 0xA5A55A5Au;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    fsm->rng_state = x;
    return x;
}

static bool is_night(uint8_t hour)
{
    return (hour >= 23u || hour < 7u);
}

static void emit_anim(chick_fsm_t *fsm, chick_clip_id_t clip, uint16_t seg, float speed, bool loop)
{
    if (fsm->dressed_neck && clip == CHICK_CLIP_SHY) {
        clip = is_night(fsm->hour_of_day) ? CHICK_CLIP_PROUD : CHICK_CLIP_HAPPY;
    }
    fsm->pending_cmd.changed = true;
    fsm->pending_cmd.clip_id = clip;
    fsm->pending_cmd.seg_idx = seg;
    fsm->pending_cmd.speed = speed;
    fsm->pending_cmd.loop = loop;
    fsm->pending_cmd.speed_only = false;
}

/* Night (23:00-07:00) uses the coop_sleep background with ground_y=412, where the
 * happy jump apex would reach into the top clock/date area (y<=201). At night every
 * positive reaction therefore uses a non-jumping clip (proud / shy) instead of happy.
 * Daytime is unchanged. */
static bool night_no_jump(const chick_fsm_t *fsm)
{
    return is_night(fsm->hour_of_day);
}

static chick_clip_id_t pick_tap_reaction(chick_fsm_t *fsm)
{
    static const chick_clip_id_t pool_day[3] = {
        CHICK_CLIP_HAPPY, CHICK_CLIP_SHY, CHICK_CLIP_PROUD
    };
    static const chick_clip_id_t pool_night[2] = {
        CHICK_CLIP_SHY, CHICK_CLIP_PROUD
    };
    const bool night = night_no_jump(fsm);
    const chick_clip_id_t *pool = night ? pool_night : pool_day;
    const uint32_t n = night ? 2u : 3u;
    uint32_t idx = xorshift32(fsm) % n;
    chick_clip_id_t chosen = pool[idx];

    /* Enforce rule: never the same clip 3 times in a row */
    if (fsm->tap_hist_len >= 2u &&
        fsm->tap_hist[0] == chosen && fsm->tap_hist[1] == chosen) {
        chosen = pool[(idx + 1u) % n];
    }
    fsm->tap_hist[0] = fsm->tap_hist[1];
    fsm->tap_hist[1] = chosen;
    if (fsm->tap_hist_len < 2u) fsm->tap_hist_len++;
    return chosen;
}


static float depth(int16_t y)
{
    return (float)(CHICK_DEFAULT_GROUND_Y - y) / (CHICK_DEFAULT_GROUND_Y - CHICK_FAR_Y);
}

float chick_meadow_scale(int16_t y)
{
    return 1.0f - 0.4f * depth(y);
}

int16_t chick_meadow_margin(int16_t y)
{
    return CHICK_SAFE_X_MIN - (int16_t)((CHICK_SAFE_X_MIN - CHICK_FAR_MARGIN) * depth(y));
}

static void reset_ground(chick_fsm_t *fsm, bool night)
{
    fsm->ground_y = night ? CHICK_NIGHT_GROUND_Y : CHICK_DEFAULT_GROUND_Y;
    fsm->pet_y = fsm->target_y = fsm->ground_y;
}

static void clamp_to_zone(chick_fsm_t *fsm)
{
    bool night = is_night(fsm->hour_of_day);
    int min = night ? CHICK_NIGHT_SAFE_X_MIN : chick_meadow_margin(fsm->ground_y);
    int max = night ? CHICK_NIGHT_SAFE_X_MAX : CHICK_SCREEN_W - min;
    if (fsm->pet_x < min) fsm->pet_x = min;
    if (fsm->pet_x > max) fsm->pet_x = max;
    min = night ? CHICK_NIGHT_SAFE_X_MIN : chick_meadow_margin((int16_t)fsm->target_y);
    max = night ? CHICK_NIGHT_SAFE_X_MAX : CHICK_SCREEN_W - min;
    if (fsm->target_x < min) fsm->target_x = min;
    if (fsm->target_x > max) fsm->target_x = max;
}

static void enter_sit_down(chick_fsm_t *fsm, uint32_t now_ms, bool from_lp, bool night_mode, chick_prio_t prio);

/* Night: before sitting down, walk back to the straw centre x=245 when
 * |x - 245| > 6; otherwise sit down directly. Daytime sits where it stands. */
static void request_sit_down(chick_fsm_t *fsm, uint32_t now_ms, bool from_lp, bool night_mode, chick_prio_t prio)
{
    if (is_night(fsm->hour_of_day) &&
        fabsf(fsm->pet_x - (float)CHICK_NIGHT_X) > (float)CHICK_NIGHT_CENTER_TOL) {
        fsm->nest_from_lp = from_lp;
        fsm->nest_night_mode = night_mode;
        fsm->nest_prio = prio;
        fsm->night_wake_buffer = false;
        fsm->target_x = (float)CHICK_NIGHT_X;
        fsm->state = CHICK_STATE_NEST_WALK;
        fsm->prio = CHICK_PRIO_AUTO_WALK;
        fsm->state_enter_ms = now_ms;
        chick_clip_id_t wclip = (fsm->target_x < fsm->pet_x) ? CHICK_CLIP_WALK_LEFT : CHICK_CLIP_WALK_RIGHT;
        emit_anim(fsm, wclip, 0, 1.0f, true);
        return;
    }
    enter_sit_down(fsm, now_ms, from_lp, night_mode, prio);
}

/* Choose a destination before walking so the grain is visible while the chick
 * is still looking around. The bill lands 72 canvas pixels beyond the feet. */
static void plan_meadow(chick_fsm_t *f, uint32_t now)
{
    uint32_t wait = f->has_roamed ? 5400u + xorshift32(f)%3601u : 1800u + xorshift32(f)%2001u;
    f->next_auto_ms = now + wait;
    f->forage = false;
    f->look_ms = 0;
    f->weather_walk = false;
    if (is_night(f->hour_of_day) || f->energy <= 35 || f->weather == SKY_RAIN) return;
    bool feeding = f->hour_of_day < 10 || (f->hour_of_day >= 16 && f->hour_of_day < 19);
    unsigned chance = feeding ? 70 : (f->hour_of_day >= 19 ? 22 : 40);
    f->forage = !f->dressed_acc && !f->last_walk_pecked && xorshift32(f)%100 < chance;
    int y = CHICK_FAR_Y + xorshift32(f) % (CHICK_DEFAULT_GROUND_Y - CHICK_FAR_Y + 1);
    int margin = chick_meadow_margin(y) + (f->forage ? 12 : 0);
    int x = margin + xorshift32(f) % (411 - 2*margin);
    if (fabsf(x-f->pet_x) < 38 + .25f*fabsf(y-f->pet_y)) {
        bool left = f->pet_x == CHICK_DEFAULT_X ? (xorshift32(f)&1u) : f->pet_x > CHICK_DEFAULT_X;
        int inset = xorshift32(f)%20;
        x = left ? margin + inset : 410 - margin - inset;
    }
    f->target_x = x;
    f->target_y = y;
    f->grain_x = x + (x < f->pet_x ? -1 : 1) * (int)(72*chick_meadow_scale(y)+.5f);
    f->grain_y = y;
}

static void start_roam(chick_fsm_t *f, uint32_t now)
{
    f->has_roamed = true;
    f->walk_speed = f->weather_walk ? (f->weather == SKY_RAIN ? 1.4f : 1.06f) : .8f + .002f*(xorshift32(f)%101u);
    f->facing_left = f->target_x < f->pet_x;
    f->state = CHICK_STATE_AUTO_WALK;
    f->prio = CHICK_PRIO_AUTO_WALK;
    f->state_enter_ms = now;
    emit_anim(f, f->facing_left ? CHICK_CLIP_WALK_LEFT : CHICK_CLIP_WALK_RIGHT,
              0, f->walk_speed, true);
}

static void emit_idle_pose(chick_fsm_t *fsm)
{
    if (fsm->profile_rest && !fsm->dressed_acc) {
        emit_anim(fsm, fsm->facing_left ? CHICK_CLIP_PECK_LEFT : CHICK_CLIP_PECK_RIGHT,
                  CHICK_SEG_PROFILE_REST, 1.0f, false);
    } else {
        bool night = is_night(fsm->hour_of_day);
        emit_anim(fsm, CHICK_CLIP_IDLE_LIFE, 0, night ? 1.0f : CHICK_IDLE_SPEED, night);
    }
}

static bool under_cap(const chick_fsm_t *f)
{
    return fabsf(f->pet_x-SHELTER_X)<=2 && fabsf((float)f->ground_y-SHELTER_Y)<=2;
}

static void enter_idle(chick_fsm_t *fsm, uint32_t now_ms)
{
    bool keep_night_grace = fsm->catch_hold_awake && is_night(fsm->hour_of_day);
    fsm->catch_hold_awake = false;
    fsm->profile_rest = !is_night(fsm->hour_of_day) &&
        (fsm->state == CHICK_STATE_PECK || fsm->state == CHICK_STATE_ACTIVITY ||
         fsm->state == CHICK_STATE_AUTO_WALK);
    fsm->state = CHICK_STATE_IDLE;
    fsm->prio = CHICK_PRIO_IDLE;
    fsm->state_enter_ms = now_ms;
    fsm->night_wake_buffer = keep_night_grace;
    if (keep_night_grace) fsm->night_wake_buffer_ms = now_ms;
    plan_meadow(fsm, now_ms);
    fsm->idle_rest_duration_ms = 0;
    if (fsm->weather==SKY_RAIN && !is_night(fsm->hour_of_day) && under_cap(fsm)) {
        fsm->facing_left = fsm->profile_rest = true;
        emit_anim(fsm, CHICK_CLIP_PECK_LEFT, CHICK_SEG_SHELTER, 1.f, false);
        return;
    }
    emit_idle_pose(fsm);
}

static void enter_sit_down(chick_fsm_t *fsm, uint32_t now_ms, bool from_lp, bool night_mode, chick_prio_t prio)
{
    fsm->state = CHICK_STATE_SIT_DOWN;
    fsm->prio = prio;
    fsm->state_enter_ms = now_ms;
    fsm->sit_from_long_press = from_lp;
    fsm->sit_night_mode = night_mode;
    fsm->sit_release_ms = 0;
    emit_anim(fsm, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_DOWN, 1.0f, false);
}

static chick_activity_t choose_activity(chick_fsm_t *f)
{
    bool quiet = (f->hour_of_day >= 11 && f->hour_of_day < 14) || f->hour_of_day >= 19;
    unsigned roll = xorshift32(f)%100;
    chick_activity_t pick;
    if (f->dressed_acc) {
        /* When wearing hat/neckwear, restrict to upright side flutter (skip 45-deg preen/look, nod doze, and scratch->peck). */
        return CHICK_FLUTTER;
    }
    if (roll < (quiet ? 46u : 10u)) pick = CHICK_NOD;
    else if (roll < (quiet ? 80u : 45u)) pick = CHICK_PREEN;
    else if (roll < 88u) pick = CHICK_LOOK;
    else pick = CHICK_FLUTTER;
    if (pick == f->last_activity) pick = pick == CHICK_PREEN ? CHICK_LOOK : CHICK_PREEN;
    return pick;
}

static void begin_activity(chick_fsm_t *f, uint32_t now, chick_activity_t activity)
{
    f->activity = f->last_activity = activity;
    f->state = CHICK_STATE_ACTIVITY;
    f->state_enter_ms = now;
    f->prio = CHICK_PRIO_AUTO_WALK;
    if (activity != CHICK_SCRATCH) f->forage = false;
    emit_anim(f, f->facing_left ? CHICK_CLIP_PECK_LEFT : CHICK_CLIP_PECK_RIGHT,
              activity, .92f + .01f*(xorshift32(f)%15), false);
}

#ifndef ESP_PLATFORM
void chick_fsm_preview_activity(chick_fsm_t *f, uint32_t now, chick_activity_t activity)
{
    if (is_night(f->hour_of_day) || f->forced_sleep || f->prio > CHICK_PRIO_AUTO_WALK) return;
    f->forage = false;
    begin_activity(f, now, activity);
}
#endif

/* Weather redirects autonomous travel only. Touch and explicit sleep win. */
void chick_fsm_weather(chick_fsm_t *f, chick_weather_t weather, uint32_t now)
{
    if (weather == f->weather) return;
    bool reroute = f->weather_walk && f->state == CHICK_STATE_AUTO_WALK;
    bool leaving_rain = f->weather == SKY_RAIN;
    f->weather = weather;
    f->weather_walk = f->visited_pool = false;
    if (is_night(f->hour_of_day) || f->forced_sleep || f->was_night) return;
    if (weather == SKY_RAIN) f->forage = false;
    if (weather == SKY_AFTER && f->state==CHICK_STATE_IDLE) f->forage=false;
    if (leaving_rain && f->state==CHICK_STATE_IDLE && under_cap(f) && weather==SKY_AFTER) {
        /* Stand up facing the pool without planning a meal between rain and play. */
        f->facing_left=f->profile_rest=true;
        f->idle_rest_duration_ms=0;
        emit_idle_pose(f);
    } else if (reroute || (leaving_rain && f->state == CHICK_STATE_IDLE)) enter_idle(f,now);
    if (f->state == CHICK_STATE_IDLE && weather == SKY_AFTER) f->next_auto_ms = now+800;
}

static void weather_trip(chick_fsm_t *f, uint32_t now)
{
    f->target_x = f->weather == SKY_RAIN ? SHELTER_X : POOL_X;
    f->target_y = f->weather == SKY_RAIN ? SHELTER_Y : POOL_Y;
    f->forage = false;
    f->weather_walk = true;
    start_roam(f, now);
}

/* Reconstruct a daytime activity only when returning from a long absence.
 * No background ticks. Short visits to settings retain their original state. */
void chick_fsm_resume_day(chick_fsm_t *f, uint32_t now, uint32_t hidden_ms)
{
    if (hidden_ms < 30000 || f->forced_sleep || f->was_night || is_night(f->hour_of_day) ||
        f->energy <= 35 || f->long_press_held || f->night_wake_buffer) return;
    if (f->state != CHICK_STATE_IDLE && f->state != CHICK_STATE_ACTIVITY &&
        f->state != CHICK_STATE_AUTO_WALK && f->state != CHICK_STATE_PECK) return;
    if (f->weather == SKY_RAIN || (f->weather == SKY_AFTER && !f->visited_pool)) {
        enter_idle(f, now);
        f->next_auto_ms = now;
        return;
    }
    f->rng_state ^= hidden_ms;
    plan_meadow(f, now);
    if (f->forage || xorshift32(f)%3 == 0) {
        start_roam(f, now);
        float fraction = .16f + .01f*(xorshift32(f)%55);
        f->pet_x += (f->target_x-f->pet_x)*fraction;
        f->pet_y += (f->target_y-f->pet_y)*fraction;
        f->ground_y = (int16_t)(f->pet_y+.5f);
    } else {
        f->facing_left = f->pet_x > CHICK_DEFAULT_X;
        begin_activity(f, now, choose_activity(f));
    }
}

bool chick_fsm_peck(chick_fsm_t *fsm, uint32_t now_ms)
{
    if (!fsm || fsm->dressed_acc || is_night(fsm->hour_of_day) || fsm->energy <= 35u ||
        (fsm->state != CHICK_STATE_IDLE && fsm->state != CHICK_STATE_AUTO_WALK)) return false;
    if (fsm->state != CHICK_STATE_AUTO_WALK) fsm->forage = false;
    fsm->look_ms = 0;
    fsm->state = CHICK_STATE_PECK;
    fsm->state_enter_ms = now_ms;
    fsm->prio = CHICK_PRIO_AUTO_WALK;
    fsm->last_walk_pecked = true;
    emit_anim(fsm, fsm->facing_left ? CHICK_CLIP_PECK_LEFT : CHICK_CLIP_PECK_RIGHT, 0,
              0.94f + (xorshift32(fsm) % 13u) * 0.01f, false);
    return true;
}

void chick_fsm_init(chick_fsm_t *fsm, uint32_t now_ms, uint8_t hour_of_day, uint32_t seed)
{
    if (!fsm) return;
    memset(fsm, 0, sizeof(*fsm));
    fsm->pet_x = (float)CHICK_DEFAULT_X;
    fsm->target_x = (float)CHICK_DEFAULT_X;
    reset_ground(fsm, is_night(hour_of_day));
    fsm->energy = 85u;
    fsm->hour_of_day = hour_of_day;
    fsm->last_interact_ms = now_ms;
    fsm->rng_state = seed ? seed : 0x13579BDFu;
    fsm->was_night = is_night(hour_of_day);
    if (is_night(hour_of_day)) {
        /* Booting directly at night: sit on the straw-nest centre. */
        fsm->pet_x = (float)CHICK_NIGHT_X;
        fsm->target_x = (float)CHICK_NIGHT_X;
        fsm->state = CHICK_STATE_SIT_LOOP;
        fsm->prio = CHICK_PRIO_IDLE;
        fsm->sit_night_mode = true;
        fsm->state_enter_ms = now_ms;
        emit_anim(fsm, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_LOOP, 1.0f, true);
    } else {
        enter_idle(fsm, now_ms);
    }
}

void chick_fsm_on_wake(chick_fsm_t *fsm, uint32_t now_ms, uint8_t hour_of_day, uint32_t idle_elapsed_sec)
{
    if (!fsm) return;
    if (fsm->was_night != is_night(hour_of_day)) reset_ground(fsm, is_night(hour_of_day));
    fsm->hour_of_day = hour_of_day;
    if (is_night(hour_of_day)) {
        /* Night wake starts from sit_sleep looping middle, on the straw centre. */
        fsm->pet_x = (float)CHICK_NIGHT_X;
        fsm->target_x = (float)CHICK_NIGHT_X;
        fsm->was_night = true;
        fsm->state = CHICK_STATE_SIT_LOOP;
        fsm->prio = CHICK_PRIO_IDLE;
        fsm->sit_night_mode = true;
        fsm->sit_from_long_press = false;
        fsm->state_enter_ms = now_ms;
        emit_anim(fsm, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_LOOP, 1.0f, true);
        return;
    }
    /* Daytime wake: occasionally sad or happy if long without interaction (>= 30 min) */
    if (idle_elapsed_sec >= 1800u && (xorshift32(fsm) % 3u) != 0u) {
        chick_clip_id_t clip = (xorshift32(fsm) & 1u) ? CHICK_CLIP_SAD : CHICK_CLIP_HAPPY;
        fsm->state = CHICK_STATE_TAP_REACT;
        fsm->prio = CHICK_PRIO_IDLE;
        fsm->state_enter_ms = now_ms;
        emit_anim(fsm, clip, 0, 1.0f, false);
    } else {
        enter_idle(fsm, now_ms);
    }
}

void chick_fsm_on_gesture(chick_fsm_t *fsm, const chick_gesture_event_t *ev, uint32_t now_ms)
{
    if (!fsm || !ev || ev->type == CHICK_GESTURE_NONE) return;
    if (ev->type != CHICK_GESTURE_LONG_PRESS_END) {
        fsm->forage = false;
        fsm->weather_walk = false;
    }
    fsm->last_interact_ms = now_ms;
    if (ev->type != CHICK_GESTURE_LONG_PRESS_END) fsm->forced_sleep = false;
    /* Any new touch interaction cancels the post-surprise night grace buffer. */
    fsm->night_wake_buffer = false;
    fsm->catch_hold_awake = false;

    switch (ev->type) {
    case CHICK_GESTURE_LONG_PRESS_START:
        /* Highest priority (5): interrupts everything including ANGRY */
        fsm->long_press_held = true;
        if (fsm->state == CHICK_STATE_ANGRY) {
            chick_clip_id_t soften = (xorshift32(fsm) & 1u) ? CHICK_CLIP_SHY
                                                     : (night_no_jump(fsm) ? CHICK_CLIP_PROUD : CHICK_CLIP_HAPPY);
            fsm->state = CHICK_STATE_SOOTHE_REACT;
            fsm->prio = CHICK_PRIO_LONG_SOOTHE;
            fsm->state_enter_ms = now_ms;
            emit_anim(fsm, soften, 0, 1.0f, false);
        } else {
            request_sit_down(fsm, now_ms, true, false, CHICK_PRIO_LONG_SOOTHE);
        }
        break;

    case CHICK_GESTURE_LONG_PRESS_END:
        fsm->long_press_held = false;
        if (fsm->sit_from_long_press &&
            (fsm->state == CHICK_STATE_SIT_DOWN || fsm->state == CHICK_STATE_SIT_LOOP)) {
            fsm->sit_release_ms = now_ms;
        }
        break;

    case CHICK_GESTURE_MULTI_TAP_ANGRY:
        /* Priority 4: interrupts tap/call/auto/idle; does not interrupt active long-press soothe */
        if (fsm->prio > CHICK_PRIO_ANGRY) return;
        fsm->state = CHICK_STATE_ANGRY;
        fsm->prio = CHICK_PRIO_ANGRY;
        fsm->state_enter_ms = now_ms;
        emit_anim(fsm, CHICK_CLIP_ANGRY, 0, 1.0f, false);
        break;

    case CHICK_GESTURE_TAP_CHICK:
        /* Priority 3: cannot interrupt ANGRY or LONG_SOOTHE */
        if (fsm->prio > CHICK_PRIO_TAP_CHICK) return;
        /* Extra tap while a tap reaction is still playing: do not hard-cut or
         * restart the clip; keep it playing and hurry it up to 1.15x. The 4th
         * tap within 1.5s arrives as MULTI_TAP_ANGRY and hard-cuts to angry. */
        if (fsm->state == CHICK_STATE_TAP_REACT) {
            fsm->pending_cmd.changed = true;
            fsm->pending_cmd.speed_only = true;
            fsm->pending_cmd.speed = CHICK_TAP_REACT_HURRY_SPEED;
            return;
        }
        /* If dozing or sleeping, play vec_surprise first! */
        if ((fsm->state == CHICK_STATE_ACTIVITY && fsm->activity == CHICK_NOD) ||
            fsm->state == CHICK_STATE_DOZE ||
            fsm->state == CHICK_STATE_SIT_DOWN ||
            fsm->state == CHICK_STATE_SIT_LOOP) {
            fsm->state = CHICK_STATE_SURPRISE_WAKE;
            fsm->prio = CHICK_PRIO_TAP_CHICK;
            fsm->state_enter_ms = now_ms;
            fsm->sit_night_mode = false;
            emit_anim(fsm, CHICK_CLIP_SURPRISE, 0, 1.0f, false);
            return;
        }
        {
            chick_clip_id_t clip = pick_tap_reaction(fsm);
            fsm->state = CHICK_STATE_TAP_REACT;
            fsm->prio = CHICK_PRIO_TAP_CHICK;
            fsm->state_enter_ms = now_ms;
            emit_anim(fsm, clip, 0, 1.0f, false);
        }
        break;

    case CHICK_GESTURE_TAP_EMPTY:
        /* Priority 2: cannot interrupt TAP_CHICK / ANGRY / LONG_SOOTHE */
        if (fsm->prio > CHICK_PRIO_TAP_EMPTY) return;
        {
            int16_t tx = ev->x;
            const bool night = is_night(fsm->hour_of_day);
            int16_t ty = fsm->ground_y;
            if (!night && ev->y >= 285) {
                ty = ev->y < CHICK_FAR_Y ? CHICK_FAR_Y : ev->y;
                if (ty > CHICK_DEFAULT_GROUND_Y) ty = CHICK_DEFAULT_GROUND_Y;
            }
            const int16_t xmin = night ? CHICK_NIGHT_SAFE_X_MIN : chick_meadow_margin(ty);
            const int16_t xmax = night ? CHICK_NIGHT_SAFE_X_MAX : CHICK_SCREEN_W - xmin;
            if (tx < xmin) tx = xmin;
            if (tx > xmax) tx = xmax;
            if (hypotf(tx - fsm->pet_x, ty - fsm->pet_y) < 12.0f) {
                /* Already there -> celebrate */
                chick_clip_id_t clip = (xorshift32(fsm) & 1u) ? (night_no_jump(fsm) ? CHICK_CLIP_SHY : CHICK_CLIP_HAPPY)
                                                     : CHICK_CLIP_PROUD;
                fsm->state = CHICK_STATE_CALL_ARRIVE;
                fsm->prio = CHICK_PRIO_TAP_EMPTY;
                fsm->state_enter_ms = now_ms;
                emit_anim(fsm, clip, 0, 1.0f, false);
            } else {
                fsm->target_x = (float)tx;
                fsm->target_y = ty;
                fsm->state = CHICK_STATE_CALL_WALK;
                fsm->prio = CHICK_PRIO_TAP_EMPTY;
                fsm->state_enter_ms = now_ms;
                chick_clip_id_t wclip = (fsm->target_x < fsm->pet_x) ? CHICK_CLIP_WALK_LEFT : CHICK_CLIP_WALK_RIGHT;
                emit_anim(fsm, wclip, 0, 1.4f, true);
            }
        }
        break;

    default:
        break;
    }
}

void chick_fsm_tick(chick_fsm_t *fsm, uint32_t dt_ms, uint32_t now_ms, bool anim_finished)
{
    if (!fsm) return;

    {
        const bool night = is_night(fsm->hour_of_day);
        if (night != fsm->was_night) reset_ground(fsm, night);
        if (night && !fsm->was_night) {
            fsm->forage = false;
            if (fsm->state == CHICK_STATE_AUTO_WALK)
                request_sit_down(fsm, now_ms, false, true, CHICK_PRIO_IDLE);
            /* Entering night mode: keep the chick inside the coop zone [195, 295]. */
            clamp_to_zone(fsm);
            /* Already asleep off the straw centre (e.g. daytime PET_SLEEP held
             * across 23:00): walk back to x=245 and sit down again. */
            if ((fsm->state == CHICK_STATE_SIT_DOWN || fsm->state == CHICK_STATE_SIT_LOOP) &&
                fabsf(fsm->pet_x - (float)CHICK_NIGHT_X) > (float)CHICK_NIGHT_CENTER_TOL) {
                request_sit_down(fsm, now_ms, false, true, CHICK_PRIO_IDLE);
            }
        }
        if (!night && fsm->was_night && !fsm->forced_sleep) {
            /* Sunrise: automatic night sleep ends; an explicit USB hold is preserved. */
            if (fsm->state == CHICK_STATE_SIT_LOOP || fsm->state == CHICK_STATE_SIT_DOWN) {
                fsm->state = CHICK_STATE_SIT_UP;
                fsm->state_enter_ms = now_ms;
                fsm->sit_night_mode = false;
                emit_anim(fsm, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_UP, 1.0f, false);
                anim_finished = false;
            } else if (fsm->state == CHICK_STATE_NEST_WALK) {
                enter_idle(fsm, now_ms);
            }
        }
        fsm->was_night = night;
    }
    clamp_to_zone(fsm);

    if (!is_night(fsm->hour_of_day) && fsm->weather==SKY_RAIN && !fsm->forced_sleep &&
        !fsm->night_wake_buffer && fsm->energy>35 && !fsm->weather_walk &&
        (fsm->state==CHICK_STATE_IDLE || fsm->state==CHICK_STATE_AUTO_WALK ||
         fsm->state==CHICK_STATE_PECK || fsm->state==CHICK_STATE_ACTIVITY)) {
        if (!under_cap(fsm)) {
            weather_trip(fsm, now_ms);
            return;
        }
        if (fsm->state==CHICK_STATE_IDLE) {
            if (fsm->pending_cmd.seg_idx != CHICK_SEG_SHELTER &&
                fsm->pending_cmd.seg_idx != CHICK_SEG_SHELTER_BLINK) enter_idle(fsm,now_ms);
            else if (anim_finished && (int32_t)(now_ms-fsm->next_auto_ms)>=0) {
                emit_anim(fsm,CHICK_CLIP_PECK_LEFT,CHICK_SEG_SHELTER_BLINK,1.f,false);
                fsm->next_auto_ms=now_ms+4300+xorshift32(fsm)%3401;
            }
            return;
        }
    }
    switch (fsm->state) {
    case CHICK_STATE_IDLE:
        if (fsm->night_wake_buffer) {
            /* Grace period after a night surprise wake / catch react: keep idle_life
             * for 2500 ms; if untouched, go back to sit-sleep. */
            if ((int32_t)(now_ms - fsm->night_wake_buffer_ms) >= (int32_t)CHICK_NIGHT_WAKE_BUFFER_MS) {
                fsm->night_wake_buffer = false;
                request_sit_down(fsm, now_ms, false, true, CHICK_PRIO_IDLE);
            }
            break;
        }
        if (is_night(fsm->hour_of_day) || fsm->energy <= 15u) {
            request_sit_down(fsm, now_ms, false, true, CHICK_PRIO_IDLE);
            break;
        }
        if (fsm->energy <= 35u && (int32_t)(now_ms - fsm->next_auto_ms) >= 0) {
            if (fsm->dressed_acc) {
                request_sit_down(fsm, now_ms, false, false, CHICK_PRIO_IDLE);
                break;
            }
            fsm->state = CHICK_STATE_DOZE;
            fsm->prio = CHICK_PRIO_IDLE;
            fsm->state_enter_ms = now_ms;
            emit_anim(fsm, CHICK_CLIP_SLEEP, 0, 1.0f, true);
            break;
        }
        if ((int32_t)(now_ms - fsm->next_auto_ms) >= 0) {
            if (fsm->weather==SKY_AFTER && !fsm->visited_pool) weather_trip(fsm,now_ms);
            else if (fsm->weather!=SKY_RAIN) start_roam(fsm, now_ms);
            else if (anim_finished) {
                fsm->next_auto_ms=now_ms+7000;
                emit_idle_pose(fsm);
            }
            break;
        }
        /* Finish the expressive idle cycle, then hold its centred end pose.
         * Do not loop the swaying clip continuously; a touch/walk can interrupt. */
        if (anim_finished) {
            if (!fsm->idle_rest_duration_ms) {
                fsm->idle_rest_started_ms = now_ms;
                fsm->idle_rest_duration_ms = CHICK_IDLE_REST_MIN_MS +
                    xorshift32(fsm) % (CHICK_IDLE_REST_MAX_MS - CHICK_IDLE_REST_MIN_MS + 1u);
            } else if (now_ms - fsm->idle_rest_started_ms >= fsm->idle_rest_duration_ms) {
                fsm->idle_rest_duration_ms = 0;
                emit_idle_pose(fsm);
            }
        }
        break;

    case CHICK_STATE_SURPRISE_WAKE:
        if (anim_finished) {
            bool night = is_night(fsm->hour_of_day);
            enter_idle(fsm, now_ms);
            if (night) {
                /* Hold idle_life for 2500 ms before returning to sit-sleep. */
                fsm->night_wake_buffer = true;
                fsm->night_wake_buffer_ms = now_ms;
            }
        }
        break;

    case CHICK_STATE_TAP_REACT:
    case CHICK_STATE_ANGRY:
    case CHICK_STATE_SOOTHE_REACT:
    case CHICK_STATE_CALL_ARRIVE:
        if (anim_finished) {
            enter_idle(fsm, now_ms);
        }
        break;

    case CHICK_STATE_SIT_DOWN:
        if (anim_finished) {
            fsm->state = CHICK_STATE_SIT_LOOP;
            fsm->state_enter_ms = now_ms;
            emit_anim(fsm, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_LOOP, 1.0f, true);
        }
        break;

    case CHICK_STATE_SIT_LOOP:
        if (fsm->sit_from_long_press && !fsm->long_press_held && fsm->sit_release_ms > 0u) {
            if (now_ms - fsm->sit_release_ms >= 1500u) {
                fsm->state = CHICK_STATE_SIT_UP;
                fsm->state_enter_ms = now_ms;
                emit_anim(fsm, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_UP, 1.0f, false);
            }
        } else if (!fsm->sit_from_long_press && !fsm->sit_night_mode) {
            /* Autonomous rest for ~6s then stand up */
            if (now_ms - fsm->state_enter_ms >= 6000u) {
                fsm->state = CHICK_STATE_SIT_UP;
                fsm->state_enter_ms = now_ms;
                emit_anim(fsm, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_UP, 1.0f, false);
            }
        }
        break;

    case CHICK_STATE_SIT_UP:
        if (anim_finished) {
            enter_idle(fsm, now_ms);
        }
        break;

    case CHICK_STATE_NEST_WALK:
    case CHICK_STATE_CALL_WALK:
    case CHICK_STATE_AUTO_WALK: {
        float spd = (fsm->state == CHICK_STATE_CALL_WALK) ? 1.4f : ((fsm->state == CHICK_STATE_NEST_WALK) ? 1.0f : fsm->walk_speed);
        float step = CHICK_WALK_BASE_PX_S * spd * ((float)dt_ms / 1000.0f);
        float diff = fsm->target_x - fsm->pet_x;
        float dy = fsm->target_y - fsm->pet_y;
        float distance = hypotf(diff, dy);
        if (!is_night(fsm->hour_of_day)) step *= chick_meadow_scale(fsm->ground_y);
        if (distance <= step) {
            fsm->pet_y = fsm->target_y;
            fsm->ground_y = (int16_t)fsm->pet_y;
            fsm->pet_x = fsm->target_x;
            if (fsm->state == CHICK_STATE_NEST_WALK) {
                enter_sit_down(fsm, now_ms, fsm->nest_from_lp, fsm->nest_night_mode, fsm->nest_prio);
            } else if (fsm->state == CHICK_STATE_CALL_WALK) {
                chick_clip_id_t clip = (xorshift32(fsm) & 1u) ? (night_no_jump(fsm) ? CHICK_CLIP_SHY : CHICK_CLIP_HAPPY)
                                                     : CHICK_CLIP_PROUD;
                fsm->state = CHICK_STATE_CALL_ARRIVE;
                fsm->state_enter_ms = now_ms;
                emit_anim(fsm, clip, 0, 1.0f, false);
            } else {
                if (fsm->weather_walk) {
                    fsm->weather_walk = false;
                    if (fsm->weather == SKY_AFTER) {
                        fsm->visited_pool = true;
                        begin_activity(fsm,now_ms,CHICK_FLUTTER);
                    } else enter_idle(fsm,now_ms);
                    break;
                }
                /* Forage only after an autonomous trip, never twice in succession. */
                if (fsm->forage && fsm->energy > 35 && !is_night(fsm->hour_of_day)) {
                    if (xorshift32(fsm)%3u) begin_activity(fsm, now_ms, CHICK_SCRATCH);
                    else chick_fsm_peck(fsm, now_ms);
                    break;
                }
                fsm->last_walk_pecked = false;
                if (fsm->energy > 35 && !is_night(fsm->hour_of_day)) {
                    if (fsm->dressed_acc && (xorshift32(fsm) % 3u) != 0u) enter_idle(fsm, now_ms);
                    else begin_activity(fsm, now_ms, choose_activity(fsm));
                } else enter_idle(fsm, now_ms);
            }
        } else {
            fsm->pet_x += diff * (step / distance);
            fsm->pet_y += dy * (step / distance);
            fsm->ground_y = (int16_t)(fsm->pet_y + 0.5f);
        }
        break;
    }

    case CHICK_STATE_ACTIVITY:
        if (is_night(fsm->hour_of_day) && fsm->prio < CHICK_PRIO_TAP_CHICK) {
            request_sit_down(fsm, now_ms, false, true, CHICK_PRIO_IDLE);
        } else if (anim_finished) {
            if (fsm->activity == CHICK_SCRATCH && fsm->energy > 35) {
                fsm->state = CHICK_STATE_AUTO_WALK;
                chick_fsm_peck(fsm, now_ms);
            } else if (fsm->activity == CHICK_NOD && xorshift32(fsm)%2) {
                request_sit_down(fsm, now_ms, false, false, CHICK_PRIO_IDLE);
            } else if ((fsm->activity == CHICK_PREEN || fsm->activity == CHICK_LOOK) &&
                       xorshift32(fsm)%3 == 0) {
                begin_activity(fsm, now_ms, CHICK_FLUTTER);
            } else enter_idle(fsm, now_ms);
        }
        break;

    case CHICK_STATE_PECK:
        if (is_night(fsm->hour_of_day)) {
            request_sit_down(fsm, now_ms, false, true, CHICK_PRIO_IDLE);
        } else if (anim_finished) {
            /* Sometimes linger upright, then take a few steps to a nearby patch. */
            if (fsm->forage && !fsm->look_ms) {
                fsm->look_ms = 550u + xorshift32(fsm)%751u;
                fsm->state_enter_ms = now_ms;
            }
            if (fsm->forage && now_ms - fsm->state_enter_ms < fsm->look_ms) break;
            if (fsm->forage && fsm->energy > 35 && xorshift32(fsm)%3u != 0) {
                int y = fsm->ground_y + (fsm->ground_y < 393 ? 18 : -18);
                int margin = chick_meadow_margin(y);
                int stride = 38 + xorshift32(fsm)%25;
                int x = (int)fsm->pet_x + (fsm->facing_left ? -stride : stride);
                if (x < margin || x > 410-margin) x = (int)fsm->pet_x + (fsm->facing_left ? stride : -stride);
                fsm->target_x = x;
                fsm->target_y = y;
                fsm->forage = false;
                start_roam(fsm, now_ms);
                break;
            }
            enter_idle(fsm, now_ms);
        }
        break;

    case CHICK_STATE_DOZE:
        /* Wake up from brief daytime doze after ~12s */
        if (now_ms - fsm->state_enter_ms >= 12000u) {
            enter_idle(fsm, now_ms);
        }
        break;
    }
}

bool chick_fsm_take_anim_cmd(chick_fsm_t *fsm, chick_anim_cmd_t *out)
{
    if (!fsm || !out || !fsm->pending_cmd.changed) return false;
    *out = fsm->pending_cmd;
    fsm->pending_cmd.changed = false;
    return true;
}

/* Ease into the sheltered pocket, keeping the feet fixed and touch in sync. */
float chick_pose_scale(const chick_fsm_t *f)
{
    if (!f || is_night(f->hour_of_day)) return 1.f;
    float normal = chick_meadow_scale(f->ground_y);
    if (!f->shelter_opacity) return normal;
    float dx=f->pet_x-SHELTER_X, dy=f->ground_y-SHELTER_Y;
    float t=1.f-(dx*dx+dy*dy)/(94.f*94.f);
    if (t<=0) return normal;
    return normal + (.60f-normal)*t*t*(3-2*t)*f->shelter_opacity/255.f;
}

chick_rect_t chick_fsm_get_hit_box(const chick_fsm_t *fsm)
{
    int16_t cx = fsm ? (int16_t)fsm->pet_x : CHICK_DEFAULT_X;
    int16_t gy = fsm ? fsm->ground_y : CHICK_DEFAULT_GROUND_Y;
    float scale = chick_pose_scale(fsm);
    chick_rect_t r = {
        .x1 = (int16_t)(cx - CHICK_HIT_HALF_W * scale),
        .y1 = (int16_t)(gy - CHICK_HIT_UP_PX * scale),
        .x2 = (int16_t)(cx + CHICK_HIT_HALF_W * scale),
        .y2 = (int16_t)(gy + 8 * scale),
    };
    if (fsm && fsm->state == CHICK_STATE_PECK) {
        /* The crest extends forward during the dip. Clip the touch rectangle
         * to the rounded lower corners, including the 8px inset. */
        int dy = r.y2 > 391 ? r.y2 - 391 : 0;
        if (dy > 103) dy = 103;
        int inset = 111 - (int)sqrtf((float)(103 * 103 - dy * dy));
        int reach = (int)(110 * scale);
        if (fsm->facing_left) r.x1 = cx - reach < inset ? inset : cx - reach;
        else r.x2 = cx + reach > 410-inset ? 410-inset : cx+reach;
    }
    return r;
}

bool chick_fsm_is_sleeping(const chick_fsm_t *fsm)
{
    if (!fsm) return false;
    return fsm->state == CHICK_STATE_SIT_DOWN || fsm->state == CHICK_STATE_SIT_LOOP ||
           fsm->state == CHICK_STATE_DOZE;
}

void chick_fsm_force_sleep(chick_fsm_t *fsm, uint32_t now_ms)
{
    if (!fsm) return;
    fsm->forced_sleep = true;
    if (fsm->state == CHICK_STATE_SIT_DOWN || fsm->state == CHICK_STATE_SIT_LOOP) {
        /* Already sitting/sleeping: keep it asleep (treat as night-style hold). */
        fsm->sit_night_mode = true;
        fsm->sit_from_long_press = false;
        return;
    }
    fsm->night_wake_buffer = false;
    fsm->catch_hold_awake = false;
    fsm->long_press_held = false;
    /* night_mode=true keeps the sit-sleep loop until PET_WAKE or a touch. */
    request_sit_down(fsm, now_ms, false, true, CHICK_PRIO_IDLE);
}

void chick_fsm_force_wake(chick_fsm_t *fsm, uint32_t now_ms)
{
    if (!fsm) return;
    fsm->forced_sleep = false;
    fsm->night_wake_buffer = false;
    if (fsm->state == CHICK_STATE_SIT_DOWN || fsm->state == CHICK_STATE_SIT_LOOP ||
        fsm->state == CHICK_STATE_DOZE) {
        fsm->state = CHICK_STATE_SURPRISE_WAKE;
        fsm->prio = CHICK_PRIO_TAP_CHICK;
        fsm->state_enter_ms = now_ms;
        fsm->sit_night_mode = false;
        fsm->sit_from_long_press = false;
        fsm->last_interact_ms = now_ms;
        emit_anim(fsm, CHICK_CLIP_SURPRISE, 0, 1.0f, false);
        return;
    }
    if (fsm->state == CHICK_STATE_SIT_UP || fsm->state == CHICK_STATE_SURPRISE_WAKE) return;
    enter_idle(fsm, now_ms);
}

void chick_fsm_catch_react(chick_fsm_t *fsm, uint32_t now_ms, chick_catch_act_t act, bool facing_left)
{
    if (!fsm) return;
    fsm->forage = false;
    fsm->weather_walk = false;
    fsm->look_ms = 0;
    fsm->profile_rest = false;
    fsm->idle_rest_duration_ms = 0;
    fsm->last_interact_ms = now_ms;
    fsm->state_enter_ms = now_ms;
    fsm->next_auto_ms = now_ms + 7000u;
    fsm->facing_left = facing_left;
    if (is_night(fsm->hour_of_day)) {
        /* Keep chick awake through pounce/hit/miss so multi-combo firefly play works;
         * after CELEBRATE ends, let the chick return to sleep naturally. */
        fsm->night_wake_buffer = true;
        fsm->night_wake_buffer_ms = now_ms;
        fsm->catch_hold_awake = (act != CHICK_CATCH_ACT_CELEBRATE);
    }

    chick_clip_id_t side_clip = facing_left ? CHICK_CLIP_PECK_LEFT : CHICK_CLIP_PECK_RIGHT;
    switch (act) {
    case CHICK_CATCH_ACT_POUNCE:
        fsm->state = CHICK_STATE_ACTIVITY;
        fsm->activity = CHICK_FLUTTER;
        fsm->prio = CHICK_PRIO_TAP_CHICK;
        emit_anim(fsm, side_clip, CHICK_FLUTTER, 1.35f, false);
        break;
    case CHICK_CATCH_ACT_HIT:
        fsm->state = CHICK_STATE_TAP_REACT;
        fsm->prio = CHICK_PRIO_TAP_CHICK;
        emit_anim(fsm, night_no_jump(fsm) ? CHICK_CLIP_PROUD : CHICK_CLIP_HAPPY, 0, 1.05f, false);
        break;
    case CHICK_CATCH_ACT_MISS:
        fsm->state = CHICK_STATE_ACTIVITY;
        fsm->activity = CHICK_LOOK;
        fsm->prio = CHICK_PRIO_TAP_CHICK;
        emit_anim(fsm, side_clip, CHICK_LOOK, 1.0f, false);
        break;
    case CHICK_CATCH_ACT_CELEBRATE:
        fsm->state = CHICK_STATE_TAP_REACT;
        fsm->prio = CHICK_PRIO_TAP_CHICK;
        emit_anim(fsm, night_no_jump(fsm) ? CHICK_CLIP_PROUD : CHICK_CLIP_HAPPY, 0, 1.18f, false);
        break;
    case CHICK_CATCH_ACT_STUNG:
        fsm->state = CHICK_STATE_TAP_REACT;
        fsm->prio = CHICK_PRIO_TAP_CHICK;
        emit_anim(fsm, CHICK_CLIP_SURPRISE, 0, 1.08f, false);
        break;
    }
}
