#include "chick_battle.h"
#include <stdio.h>
#include <string.h>

static const uint8_t STAGGER_DMG[5] = {6, 7, 8, 9, 16};

static uint32_t rng_next(chick_battle_t *b)
{
    uint32_t x = b->rng ? b->rng : 0xA341316Cu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    b->rng = x;
    return x;
}

static void popup(chick_battle_t *b, const char *text)
{
    snprintf(b->popup, sizeof(b->popup), "%s", text);
    b->popup_ms = 700;
}

static void sfx(chick_battle_t *b, chick_battle_sfx_t id)
{
    b->pending_sfx = id;
}

static void juice(chick_battle_t *b, uint16_t hitstop, uint8_t shake, uint16_t flash)
{
    if (hitstop > b->hitstop_ms) b->hitstop_ms = hitstop;
    if (shake) {
        b->shake_ms = 160;
        b->shake_px = shake;
    }
    if (flash > b->flash_ms) b->flash_ms = flash;
}

static chick_battle_dir_t step_dir(chick_battle_step_t step)
{
    switch (step) {
    case CHICK_BATTLE_STEP_SWEEP_FAST:
    case CHICK_BATTLE_STEP_SWEEP_SLOW:
    case CHICK_BATTLE_STEP_ROLL:
        return CHICK_BATTLE_DIR_UP;
    case CHICK_BATTLE_STEP_SLAM_SLOW:
    case CHICK_BATTLE_STEP_SLAM_FAST:
        return CHICK_BATTLE_DIR_DOWN;
    case CHICK_BATTLE_STEP_FISSURE:
        return CHICK_BATTLE_DIR_LEFT;
    default:
        return CHICK_BATTLE_DIR_RIGHT;
    }
}

static void step_timing(chick_battle_step_t step, uint16_t *tell, uint16_t *ring, bool *feint, bool *red)
{
    *feint = false;
    *red = false;
    switch (step) {
    case CHICK_BATTLE_STEP_LUNGE_FAST:
    case CHICK_BATTLE_STEP_HORN:
        *tell = 170; *ring = (uint16_t)(CHICK_BATTLE_RING_MS * 64 / 100); break;
    case CHICK_BATTLE_STEP_SWEEP_FAST:
        *tell = 150; *ring = (uint16_t)(CHICK_BATTLE_RING_MS * 58 / 100); break;
    case CHICK_BATTLE_STEP_SLAM_SLOW:
        *tell = 180; *ring = (uint16_t)(CHICK_BATTLE_RING_MS * 136 / 100); break;
    case CHICK_BATTLE_STEP_LUNGE_FEINT:
        *tell = 260; *ring = (uint16_t)(CHICK_BATTLE_RING_MS * 92 / 100); *feint = true; break;
    case CHICK_BATTLE_STEP_SWEEP_SLOW:
        *tell = 210; *ring = (uint16_t)(CHICK_BATTLE_RING_MS * 124 / 100); break;
    case CHICK_BATTLE_STEP_SLAM_FAST:
        *tell = 150; *ring = (uint16_t)(CHICK_BATTLE_RING_MS * 66 / 100); break;
    case CHICK_BATTLE_STEP_ROLL:
        *tell = 240; *ring = 340; break;
    case CHICK_BATTLE_STEP_FISSURE:
        *tell = 240; *ring = 440; *red = true; break;
    default:
        *tell = 200; *ring = 600; break;
    }
    if (*tell < 140) *tell = 140;
}

static uint8_t pattern_steps(chick_battle_pattern_t p, chick_battle_step_t *out)
{
    switch (p) {
    case CHICK_BATTLE_PAT_COMBO:
        out[0] = CHICK_BATTLE_STEP_LUNGE_FAST;
        out[1] = CHICK_BATTLE_STEP_SWEEP_FAST;
        out[2] = CHICK_BATTLE_STEP_SLAM_SLOW;
        return 3;
    case CHICK_BATTLE_PAT_FEINT:
        out[0] = CHICK_BATTLE_STEP_LUNGE_FEINT;
        out[1] = CHICK_BATTLE_STEP_SWEEP_SLOW;
        out[2] = CHICK_BATTLE_STEP_SLAM_FAST;
        return 3;
    case CHICK_BATTLE_PAT_FISSURE:
        out[0] = CHICK_BATTLE_STEP_FISSURE;
        return 1;
    case CHICK_BATTLE_PAT_HORN:
        out[0] = CHICK_BATTLE_STEP_HORN;
        return 1;
    default:
        out[0] = CHICK_BATTLE_STEP_ROLL;
        return 1;
    }
}

static int pattern_weight(const chick_battle_t *b, chick_battle_pattern_t p)
{
    if (b->repeat_count >= 2 && (uint8_t)p == b->last_pattern) return 0;
    if (p == CHICK_BATTLE_PAT_FEINT && b->boss_hp > CHICK_BATTLE_BOSS_HP / 2) return 0;
    int w = 10;
    bool phase2 = b->boss_hp <= CHICK_BATTLE_BOSS_HP / 2;
    if (b->posture <= 2 && (p == CHICK_BATTLE_PAT_COMBO || p == CHICK_BATTLE_PAT_FEINT || p == CHICK_BATTLE_PAT_FISSURE))
        w = w * 22 / 10;
    if (phase2 && (p == CHICK_BATTLE_PAT_FISSURE || p == CHICK_BATTLE_PAT_FEINT))
        w = w * 22 / 10;
    return w;
}

static chick_battle_pattern_t pick_pattern(chick_battle_t *b)
{
    if (b->turn_count == 0) return CHICK_BATTLE_PAT_ROLL;
    int weights[5];
    int sum = 0;
    for (int i = 0; i < 5; ++i) {
        weights[i] = pattern_weight(b, (chick_battle_pattern_t)i);
        sum += weights[i];
    }
    if (sum <= 0) return CHICK_BATTLE_PAT_ROLL;
    int roll = (int)(rng_next(b) % (uint32_t)sum);
    for (int i = 0; i < 5; ++i) {
        roll -= weights[i];
        if (roll < 0) return (chick_battle_pattern_t)i;
    }
    return CHICK_BATTLE_PAT_COMBO;
}

static void note_pattern(chick_battle_t *b, chick_battle_pattern_t p)
{
    if ((uint8_t)p == b->last_pattern) b->repeat_count++;
    else {
        b->last_pattern = (uint8_t)p;
        b->repeat_count = 1;
    }
}

static void launch_step(chick_battle_t *b, uint8_t step_idx)
{
    chick_battle_step_t steps[3];
    uint8_t total = pattern_steps(b->pattern, steps);
    if (step_idx >= total) return;
    b->step_idx = step_idx;
    b->step_total = total;
    b->step = steps[step_idx];
    bool feint = false, red = false;
    step_timing(b->step, &b->tell_dur, &b->ring_dur, &feint, &red);
    if (b->boss_hp <= CHICK_BATTLE_BOSS_HP / 2) {
        b->tell_dur = (uint16_t)(b->tell_dur * 87 / 100);
        b->ring_dur = (uint16_t)(b->ring_dur * 87 / 100);
        if (b->tell_dur < 140) b->tell_dur = 140;
    }
    b->feint = feint;
    b->unblockable = red;
    b->expect_dir = step_dir(b->step);
    b->tell_ms = 0;
    b->ring_ms = 0;
    b->feint_triggered = false;
    b->feint_pause_ms = 0;
    b->mode = CHICK_BATTLE_MODE_TELL;
    b->beetle_pose = (b->step == CHICK_BATTLE_STEP_ROLL) ? 4 : 1;
    b->boulder_live = (b->step == CHICK_BATTLE_STEP_ROLL);
    b->boulder_x = 300;
    if (red) sfx(b, CHICK_BATTLE_SFX_DANGER);
}

static void start_attack(chick_battle_t *b)
{
    b->pattern = pick_pattern(b);
    note_pattern(b, b->pattern);
    launch_step(b, 0);
}

static void check_end(chick_battle_t *b)
{
    if (b->boss_hp <= 0) {
        b->boss_hp = 0;
        b->mode = CHICK_BATTLE_MODE_VICTORY;
        b->beetle_pose = 3;
        popup(b, "净化成功");
        sfx(b, CHICK_BATTLE_SFX_WIN);
        juice(b, 90, 8, 80);
    } else if (b->player_hp <= 0) {
        b->player_hp = 0;
        b->mode = CHICK_BATTLE_MODE_DEFEAT;
        popup(b, "再试一次");
        sfx(b, CHICK_BATTLE_SFX_LOSE);
    }
}

static void begin_gap(chick_battle_t *b, uint16_t ms)
{
    b->mode = CHICK_BATTLE_MODE_GAP;
    b->gap_ms = ms;
    b->boulder_live = false;
    b->beetle_pose = 0;
    if (b->chick_pose != 3) b->chick_pose = 0;
}

static void drain_stage2(chick_battle_t *b, float amount)
{
    if (b->form != 2) return;
    b->energy -= amount;
    if (b->energy <= 0.01f) {
        b->energy = 0;
        b->form = 1;
        popup(b, "变身结束");
    }
}

static void after_defense(chick_battle_t *b)
{
    check_end(b);
    if (b->mode == CHICK_BATTLE_MODE_VICTORY || b->mode == CHICK_BATTLE_MODE_DEFEAT) return;
    if (b->posture <= 0) {
        b->mode = CHICK_BATTLE_MODE_STAGGER;
        b->stagger_ms = CHICK_BATTLE_STAGGER_MS;
        b->stagger_hits = 0;
        b->stagger_cd_ms = 0;
        b->stagger_healed = false;
        b->beetle_pose = 3;
        popup(b, "破防");
        sfx(b, CHICK_BATTLE_SFX_STAGGER);
        juice(b, 90, 10, 90);
        return;
    }
    if (b->step_idx + 1 < b->step_total) {
        b->chain_next = true;
        begin_gap(b, 90);
        return;
    }
    if (b->form == 2) drain_stage2(b, 0.5f);
    b->turn_count++;
    begin_gap(b, 680);
}

static void add_energy(chick_battle_t *b, float v)
{
    if (b->form == 2) {
        b->energy += v;
        if (b->energy > 3.0f) b->energy = 3.0f;
        return;
    }
    b->energy += v;
    if (b->energy > 3.0f) b->energy = 3.0f;
}

static void resolve(chick_battle_t *b, chick_battle_grade_t grade, chick_battle_dir_t dir)
{
    b->last_grade = grade;
    b->last_dir = dir;
    bool success = (grade == CHICK_BATTLE_GRADE_PERFECT || grade == CHICK_BATTLE_GRADE_GOOD);
    if (success && b->unblockable && dir != CHICK_BATTLE_DIR_LEFT) {
        success = false;
        grade = CHICK_BATTLE_GRADE_DANGER;
    }
    if (success && !b->unblockable && dir != CHICK_BATTLE_DIR_LEFT && dir != b->expect_dir) {
        success = false;
        grade = CHICK_BATTLE_GRADE_WRONG;
    }

    if (success) {
        bool safe_left = (dir == CHICK_BATTLE_DIR_LEFT && !b->unblockable);
        if (!safe_left) {
            if (grade == CHICK_BATTLE_GRADE_PERFECT) {
                add_energy(b, 1.0f);
                if (b->posture > 0) b->posture--;
                int dmg = CHICK_BATTLE_PERFECT_DMG;
                if (b->form == 2) dmg = (dmg * 125 + 50) / 100;
                b->boss_hp -= dmg;
                popup(b, "精准");
                sfx(b, CHICK_BATTLE_SFX_PERFECT);
                juice(b, (uint16_t)(CHICK_BATTLE_HITSTOP_MS * 145 / 100), 10, 70);
                b->vfx_kind = 2;
                b->vfx_ms = 180;
                b->chick_pose = 2;
            } else {
                if (b->form == 1) add_energy(b, 0.5f);
                b->boss_hp -= CHICK_BATTLE_GOOD_DMG;
                popup(b, dir == CHICK_BATTLE_DIR_LEFT ? "闪避" : "格挡");
                sfx(b, dir == CHICK_BATTLE_DIR_LEFT ? CHICK_BATTLE_SFX_DODGE : CHICK_BATTLE_SFX_PARRY);
                juice(b, 34, 4, 40);
                b->chick_pose = 1;
            }
            b->beetle_pose = 3;
            b->chick_anim_ms = 280;
        } else {
            popup(b, "闪避");
            sfx(b, CHICK_BATTLE_SFX_DODGE);
            b->chick_pose = 1;
            b->chick_anim_ms = 240;
        }
        if (b->step == CHICK_BATTLE_STEP_ROLL && grade == CHICK_BATTLE_GRADE_PERFECT) {
            b->boulder_live = false;
        }
    } else {
        int dmg = b->unblockable ? CHICK_BATTLE_DANGER_DMG : CHICK_BATTLE_ENEMY_DMG;
        b->player_hp -= dmg;
        if (b->form == 2) drain_stage2(b, 0.5f);
        if (grade == CHICK_BATTLE_GRADE_EARLY) popup(b, "太早了");
        else if (grade == CHICK_BATTLE_GRADE_WRONG) popup(b, "方向错误");
        else if (b->unblockable) popup(b, "左闪");
        else popup(b, "漏接");
        sfx(b, b->unblockable ? CHICK_BATTLE_SFX_DANGER : CHICK_BATTLE_SFX_HIT);
        juice(b, 45, 8, 50);
        b->chick_pose = 3;
        b->chick_anim_ms = 320;
        b->beetle_pose = 2;
    }
    b->boulder_live = false;
    after_defense(b);
}

static void finish_stagger(chick_battle_t *b)
{
    b->stagger_ms = 0;
    b->posture = CHICK_BATTLE_POSTURE_MAX;
    check_end(b);
    if (b->mode == CHICK_BATTLE_MODE_VICTORY || b->mode == CHICK_BATTLE_MODE_DEFEAT) return;
    if (b->form == 2) drain_stage2(b, 0.5f);
    b->turn_count++;
    begin_gap(b, 680);
}

static void stagger_tap(chick_battle_t *b)
{
    if (b->mode != CHICK_BATTLE_MODE_STAGGER) return;
    if (b->stagger_hits >= CHICK_BATTLE_STAGGER_HITS) {
        finish_stagger(b);
        return;
    }
    if (b->stagger_hits > 0 && b->stagger_cd_ms > 0) return;
    uint8_t idx = b->stagger_hits;
    int dmg = STAGGER_DMG[idx];
    b->stagger_hits++;
    b->stagger_cd_ms = CHICK_BATTLE_STAGGER_CD_MS;
    b->boss_hp -= dmg;
    b->chick_pose = 2;
    b->chick_anim_ms = (idx + 1 >= CHICK_BATTLE_STAGGER_HITS) ? 300 : 140;
    b->vfx_kind = 1;
    b->vfx_ms = 140;
    juice(b, idx + 1 >= CHICK_BATTLE_STAGGER_HITS ? 90 : 32, 4, 30);
    sfx(b, CHICK_BATTLE_SFX_CHIRP);
    check_end(b);
    if (b->mode == CHICK_BATTLE_MODE_VICTORY) return;
    if (b->stagger_hits >= CHICK_BATTLE_STAGGER_HITS) finish_stagger(b);
}

static void stagger_heal(chick_battle_t *b)
{
    if (b->mode != CHICK_BATTLE_MODE_STAGGER || b->stagger_healed) return;
    b->stagger_healed = true;
    int before = b->player_hp;
    b->player_hp += CHICK_BATTLE_HEAL_HP;
    if (b->player_hp > CHICK_BATTLE_PLAYER_HP) b->player_hp = CHICK_BATTLE_PLAYER_HP;
    (void)before;
    popup(b, "调息+16");
    sfx(b, CHICK_BATTLE_SFX_HEAL);
    finish_stagger(b);
}

static bool can_evolve(const chick_battle_t *b)
{
    return b->form == 1 && b->energy >= 2.99f && b->player_hp > 0 && b->boss_hp > 0 &&
           (b->mode == CHICK_BATTLE_MODE_GAP || b->mode == CHICK_BATTLE_MODE_TELL ||
            b->mode == CHICK_BATTLE_MODE_RING);
}

static bool can_ult(const chick_battle_t *b)
{
    return b->form == 2 && b->energy > 0.01f && b->player_hp > 0 && b->boss_hp > 0 &&
           (b->mode == CHICK_BATTLE_MODE_GAP || b->mode == CHICK_BATTLE_MODE_TELL ||
            b->mode == CHICK_BATTLE_MODE_RING || b->mode == CHICK_BATTLE_MODE_STAGGER);
}

static void start_evolve(chick_battle_t *b)
{
    b->mode = CHICK_BATTLE_MODE_EVOLVE;
    b->evolve_ms = 0;
    b->energy = 0;
    sfx(b, CHICK_BATTLE_SFX_EVOLVE);
    juice(b, 40, 6, 80);
}

static void finish_evolve(chick_battle_t *b)
{
    b->form = 2;
    b->energy = 3.0f;
    if (b->posture > 0) b->posture--;
    b->beetle_x = 324;
    popup(b, "气浪震退");
    juice(b, 75, 8, 90);
    if (b->posture <= 0) {
        b->mode = CHICK_BATTLE_MODE_STAGGER;
        b->stagger_ms = CHICK_BATTLE_STAGGER_MS;
        b->stagger_hits = 0;
        b->stagger_healed = false;
        b->beetle_pose = 3;
        sfx(b, CHICK_BATTLE_SFX_STAGGER);
    } else {
        begin_gap(b, 680);
    }
}

static void start_ult(chick_battle_t *b)
{
    b->mode = CHICK_BATTLE_MODE_ULT;
    b->ult_ms = 0;
    b->qte_index = 0;
    b->qte_hits = 0;
    for (int attempt = 0; attempt < 12; ++attempt) {
        for (int i = 0; i < 3; ++i) b->qte_seq[i] = (uint8_t)(1u + (rng_next(b) % 4u));
        if (!(b->qte_seq[0] == b->qte_seq[1] && b->qte_seq[1] == b->qte_seq[2])) break;
    }
    b->chick_pose = 4;
    sfx(b, CHICK_BATTLE_SFX_QTE);
}

static void finish_ult(chick_battle_t *b)
{
    int dmg = 14 * b->qte_hits + (b->qte_hits == 3 ? 20 : 0);
    if (b->qte_hits == 3) dmg += 8;
    b->boss_hp -= dmg;
    b->form = 1;
    b->energy = 0;
    b->chick_pose = 2;
    popup(b, b->qte_hits == 3 ? "必杀" : "必杀收尾");
    juice(b, 90, 10, 100);
    b->vfx_kind = 1;
    b->vfx_ms = 220;
    check_end(b);
    if (b->mode == CHICK_BATTLE_MODE_VICTORY || b->mode == CHICK_BATTLE_MODE_DEFEAT) return;
    b->turn_count++;
    begin_gap(b, 680);
}

void chick_battle_init(chick_battle_t *b, uint32_t seed)
{
    memset(b, 0, sizeof(*b));
    b->rng = seed ? seed : 0xC0FFEEu;
    chick_battle_reset(b);
}

void chick_battle_reset(chick_battle_t *b)
{
    uint32_t rng = b->rng;
    memset(b, 0, sizeof(*b));
    b->rng = rng;
    b->mode = CHICK_BATTLE_MODE_INTRO;
    b->player_hp = CHICK_BATTLE_PLAYER_HP;
    b->boss_hp = CHICK_BATTLE_BOSS_HP;
    b->posture = CHICK_BATTLE_POSTURE_MAX;
    b->form = 1;
    b->chick_x = 112;
    b->chick_y = 316;
    b->beetle_x = 298;
    b->beetle_y = 306;
    b->intro_ms = 0;
    b->last_pattern = 255;
    popup(b, "战斗开始");
}

chick_battle_dir_t chick_battle_classify_swipe(int dx, int dy)
{
    int adx = dx < 0 ? -dx : dx;
    int ady = dy < 0 ? -dy : dy;
    int dist2 = dx * dx + dy * dy;
    if (dist2 < CHICK_BATTLE_SWIPE_PX * CHICK_BATTLE_SWIPE_PX) return CHICK_BATTLE_DIR_RIGHT;
    int major = adx > ady ? adx : ady;
    if (major <= 0) return CHICK_BATTLE_DIR_RIGHT;
    int diff = adx > ady ? adx - ady : ady - adx;
    if (diff * 100 < major * 30) return CHICK_BATTLE_DIR_NONE;
    if (adx >= ady) return dx > 0 ? CHICK_BATTLE_DIR_RIGHT : CHICK_BATTLE_DIR_LEFT;
    return dy < 0 ? CHICK_BATTLE_DIR_UP : CHICK_BATTLE_DIR_DOWN;
}

chick_battle_grade_t chick_battle_grade_timing(int dt_ms)
{
    int adt = dt_ms < 0 ? -dt_ms : dt_ms;
    if (adt <= CHICK_BATTLE_PERFECT_MS) return CHICK_BATTLE_GRADE_PERFECT;
    if (adt <= CHICK_BATTLE_GOOD_MS) return CHICK_BATTLE_GRADE_GOOD;
    return dt_ms < 0 ? CHICK_BATTLE_GRADE_EARLY : CHICK_BATTLE_GRADE_MISS;
}

bool chick_battle_hit_action_btn(int x, int y)
{
    return x >= CHICK_BATTLE_BTN_X && x < CHICK_BATTLE_BTN_X + CHICK_BATTLE_BTN_W &&
           y >= CHICK_BATTLE_BTN_Y && y < CHICK_BATTLE_BTN_Y + CHICK_BATTLE_BTN_H;
}

bool chick_battle_hit_back_btn(int x, int y)
{
    return x >= CHICK_BATTLE_BACK_X && x < CHICK_BATTLE_BACK_X + CHICK_BATTLE_BACK_W &&
           y >= CHICK_BATTLE_BACK_Y && y < CHICK_BATTLE_BACK_Y + CHICK_BATTLE_BACK_H;
}

bool chick_battle_hit_retry_btn(int x, int y)
{
    return x >= CHICK_BATTLE_RETRY_X && x < CHICK_BATTLE_RETRY_X + CHICK_BATTLE_RETRY_W &&
           y >= CHICK_BATTLE_RETRY_Y && y < CHICK_BATTLE_RETRY_Y + CHICK_BATTLE_RETRY_H;
}

bool chick_battle_wants_exit(const chick_battle_t *b)
{
    return b && b->exit_requested;
}

void chick_battle_force_pattern(chick_battle_t *b, chick_battle_pattern_t pat)
{
    b->pattern = pat;
    note_pattern(b, pat);
    launch_step(b, 0);
}

void chick_battle_force_energy(chick_battle_t *b, float energy) { b->energy = energy; }
void chick_battle_force_form(chick_battle_t *b, uint8_t form) { b->form = form ? form : 1; }

chick_battle_sfx_t chick_battle_take_sfx(chick_battle_t *b)
{
    chick_battle_sfx_t id = b->pending_sfx;
    b->pending_sfx = CHICK_BATTLE_SFX_NONE;
    return id;
}

void chick_battle_input_dir(chick_battle_t *b, chick_battle_dir_t dir)
{
    if (!b || dir == CHICK_BATTLE_DIR_NONE) return;
    if (b->mode == CHICK_BATTLE_MODE_INTRO) {
        b->mode = CHICK_BATTLE_MODE_GAP;
        b->gap_ms = 450;
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_VICTORY || b->mode == CHICK_BATTLE_MODE_DEFEAT) {
        chick_battle_reset(b);
        b->mode = CHICK_BATTLE_MODE_GAP;
        b->gap_ms = 450;
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_STAGGER) {
        if (dir == CHICK_BATTLE_DIR_DOWN) stagger_heal(b);
        else stagger_tap(b);
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_ULT) {
        if (b->qte_index < 3 && (uint8_t)dir == b->qte_seq[b->qte_index]) {
            b->qte_index++;
            b->qte_hits++;
            sfx(b, CHICK_BATTLE_SFX_QTE);
            if (b->qte_index >= 3) finish_ult(b);
        }
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_TELL) {
        resolve(b, CHICK_BATTLE_GRADE_EARLY, dir);
        return;
    }
    if (b->mode != CHICK_BATTLE_MODE_RING) return;
    if (b->feint_pause_ms > 0) {
        resolve(b, CHICK_BATTLE_GRADE_EARLY, dir);
        return;
    }
    uint16_t elapsed = b->ring_ms;
    if (dir == CHICK_BATTLE_DIR_RIGHT && b->down_mode == CHICK_BATTLE_MODE_RING)
        elapsed = b->down_ring_ms;
    int dt = (int)elapsed - (int)b->ring_dur;
    chick_battle_grade_t g = chick_battle_grade_timing(dt);
    resolve(b, g, dir);
}

void chick_battle_pointer(chick_battle_t *b, bool pressed, int16_t x, int16_t y)
{
    if (!b) return;
    if (pressed) {
        if (!b->pointer_down) {
            b->pointer_down = true;
            b->swipe_fired = false;
            b->ptr_x0 = b->ptr_x = x;
            b->ptr_y0 = b->ptr_y = y;
            b->down_ring_ms = b->ring_ms;
            b->down_mode = b->mode;
            if (chick_battle_hit_back_btn(x, y)) {
                b->exit_requested = true;
                b->swipe_fired = true;
                return;
            }
            if ((b->mode == CHICK_BATTLE_MODE_VICTORY || b->mode == CHICK_BATTLE_MODE_DEFEAT) &&
                chick_battle_hit_retry_btn(x, y)) {
                chick_battle_input_dir(b, CHICK_BATTLE_DIR_RIGHT);
                b->swipe_fired = true;
                return;
            }
            if (chick_battle_hit_action_btn(x, y) && (can_evolve(b) || can_ult(b))) {
                if (can_evolve(b)) start_evolve(b);
                else start_ult(b);
                b->swipe_fired = true;
                return;
            }
        } else {
            b->ptr_x = x;
            b->ptr_y = y;
            if (b->swipe_fired) return;
            int dx = x - b->ptr_x0;
            int dy = y - b->ptr_y0;
            chick_battle_dir_t dir = chick_battle_classify_swipe(dx, dy);
            int dist2 = dx * dx + dy * dy;
            if (dist2 >= CHICK_BATTLE_SWIPE_PX * CHICK_BATTLE_SWIPE_PX && dir != CHICK_BATTLE_DIR_NONE) {
                b->swipe_fired = true;
                if (dir != CHICK_BATTLE_DIR_RIGHT || b->mode == CHICK_BATTLE_MODE_ULT)
                    chick_battle_input_dir(b, dir);
            }
        }
    } else if (b->pointer_down) {
        b->pointer_down = false;
        if (!b->swipe_fired) {
            chick_battle_input_dir(b, CHICK_BATTLE_DIR_RIGHT);
        }
    }
}

void chick_battle_tick(chick_battle_t *b, uint32_t dt_ms)
{
    if (!b || dt_ms == 0) return;
    b->now_ms += dt_ms;
    if (b->hitstop_ms) {
        if (b->hitstop_ms > dt_ms) {
            b->hitstop_ms = (uint16_t)(b->hitstop_ms - dt_ms);
            return;
        }
        dt_ms -= b->hitstop_ms;
        b->hitstop_ms = 0;
        if (dt_ms == 0) return;
    }
    if (b->shake_ms) b->shake_ms = b->shake_ms > dt_ms ? (uint16_t)(b->shake_ms - dt_ms) : 0;
    if (b->flash_ms) b->flash_ms = b->flash_ms > dt_ms ? (uint16_t)(b->flash_ms - dt_ms) : 0;
    if (b->popup_ms && b->popup_ms != 0xFFFFu)
        b->popup_ms = b->popup_ms > dt_ms ? (uint16_t)(b->popup_ms - dt_ms) : 0;
    if (b->vfx_ms) b->vfx_ms = b->vfx_ms > dt_ms ? (uint16_t)(b->vfx_ms - dt_ms) : 0;
    if (b->chick_anim_ms) {
        b->chick_anim_ms = b->chick_anim_ms > dt_ms ? (uint16_t)(b->chick_anim_ms - dt_ms) : 0;
        if (b->chick_anim_ms == 0 && b->chick_pose != 4) b->chick_pose = 0;
    }
    if (b->stagger_cd_ms) b->stagger_cd_ms = b->stagger_cd_ms > dt_ms ? (uint16_t)(b->stagger_cd_ms - dt_ms) : 0;

    if (b->mode == CHICK_BATTLE_MODE_INTRO) {
        b->intro_ms = (uint16_t)(b->intro_ms + dt_ms);
        if (b->intro_ms >= 900) {
            b->mode = CHICK_BATTLE_MODE_GAP;
            b->gap_ms = 450;
        }
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_GAP) {
        /* chained combo uses gap then next step; detect by remaining steps via tell reset */
        if (b->gap_ms > dt_ms) {
            b->gap_ms = (uint16_t)(b->gap_ms - dt_ms);
            return;
        }
        b->gap_ms = 0;
        if (b->chain_next) {
            b->chain_next = false;
            launch_step(b, (uint8_t)(b->step_idx + 1));
        } else {
            b->step_total = 0;
            start_attack(b);
        }
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_TELL) {
        b->tell_ms = (uint16_t)(b->tell_ms + dt_ms);
        if (b->boulder_live) b->boulder_x = 300;
        if (b->tell_ms >= b->tell_dur) {
            b->mode = CHICK_BATTLE_MODE_RING;
            b->ring_ms = 0;
            b->beetle_pose = (b->step == CHICK_BATTLE_STEP_ROLL) ? 4 : 2;
        }
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_RING) {
        if (b->feint && !b->feint_triggered && b->ring_dur > 0 &&
            b->ring_ms >= (uint16_t)(b->ring_dur * 48 / 100)) {
            b->feint_triggered = true;
            b->feint_pause_ms = 180;
        }
        if (b->feint_pause_ms) {
            if (b->feint_pause_ms > dt_ms) {
                b->feint_pause_ms = (uint16_t)(b->feint_pause_ms - dt_ms);
                return;
            }
            dt_ms -= b->feint_pause_ms;
            b->feint_pause_ms = 0;
        }
        b->ring_ms = (uint16_t)(b->ring_ms + dt_ms);
        if (b->boulder_live && b->ring_dur) {
            int p = (int)b->ring_ms * 100 / (int)b->ring_dur;
            if (p > 100) p = 100;
            b->boulder_x = (int16_t)(300 - (300 - 150) * p / 100);
        }
        if (b->ring_ms > b->ring_dur + CHICK_BATTLE_GOOD_MS) {
            resolve(b, CHICK_BATTLE_GRADE_MISS, CHICK_BATTLE_DIR_NONE);
        }
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_STAGGER) {
        if (b->stagger_ms > dt_ms) b->stagger_ms = (uint16_t)(b->stagger_ms - dt_ms);
        else finish_stagger(b);
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_EVOLVE) {
        b->evolve_ms = (uint16_t)(b->evolve_ms + dt_ms);
        if (b->evolve_ms >= 900) finish_evolve(b);
        return;
    }
    if (b->mode == CHICK_BATTLE_MODE_ULT) {
        b->ult_ms = (uint16_t)(b->ult_ms + dt_ms);
        if (b->ult_ms >= CHICK_BATTLE_ULT_QTE_MS) finish_ult(b);
    }
}
