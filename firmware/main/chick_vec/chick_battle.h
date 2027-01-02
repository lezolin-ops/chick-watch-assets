#pragma once
/* Stage 1 Rock Beetle battle: pure C FSM, gestures, and timing.
 * Host tests link this without LVGL. Visuals live in chick_battle_view. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_BATTLE_PLAYER_HP        80
#define CHICK_BATTLE_BOSS_HP          240
#define CHICK_BATTLE_POSTURE_MAX      4
#define CHICK_BATTLE_HEAL_HP          16
#define CHICK_BATTLE_STAGGER_MS       2200u
#define CHICK_BATTLE_STAGGER_HITS     5
#define CHICK_BATTLE_STAGGER_CD_MS    140u
#define CHICK_BATTLE_ULT_QTE_MS       1800u
#define CHICK_BATTLE_SWIPE_PX         20
#define CHICK_BATTLE_LATENCY_MS       40
#define CHICK_BATTLE_PERFECT_MS       (105 + CHICK_BATTLE_LATENCY_MS)
#define CHICK_BATTLE_GOOD_MS          (200 + CHICK_BATTLE_LATENCY_MS)
#define CHICK_BATTLE_RING_MS          920
#define CHICK_BATTLE_HITSTOP_MS       75
#define CHICK_BATTLE_SHAKE_PX         8
#define CHICK_BATTLE_ENEMY_DMG        22
#define CHICK_BATTLE_DANGER_DMG       28
#define CHICK_BATTLE_PERFECT_DMG      10
#define CHICK_BATTLE_GOOD_DMG         7

#define CHICK_BATTLE_BTN_X 264
#define CHICK_BATTLE_BTN_Y 436
#define CHICK_BATTLE_BTN_W 108
#define CHICK_BATTLE_BTN_H 40
#define CHICK_BATTLE_BACK_X 28
#define CHICK_BATTLE_BACK_Y 28
#define CHICK_BATTLE_BACK_W 64
#define CHICK_BATTLE_BACK_H 36
#define CHICK_BATTLE_RETRY_X 118
#define CHICK_BATTLE_RETRY_Y 430
#define CHICK_BATTLE_RETRY_W 174
#define CHICK_BATTLE_RETRY_H 44

typedef enum {
    CHICK_BATTLE_DIR_NONE = 0,
    CHICK_BATTLE_DIR_RIGHT,
    CHICK_BATTLE_DIR_LEFT,
    CHICK_BATTLE_DIR_UP,
    CHICK_BATTLE_DIR_DOWN
} chick_battle_dir_t;

typedef enum {
    CHICK_BATTLE_GRADE_NONE = 0,
    CHICK_BATTLE_GRADE_PERFECT,
    CHICK_BATTLE_GRADE_GOOD,
    CHICK_BATTLE_GRADE_MISS,
    CHICK_BATTLE_GRADE_EARLY,
    CHICK_BATTLE_GRADE_WRONG,
    CHICK_BATTLE_GRADE_DANGER
} chick_battle_grade_t;

typedef enum {
    CHICK_BATTLE_MODE_INTRO = 0,
    CHICK_BATTLE_MODE_GAP,
    CHICK_BATTLE_MODE_TELL,
    CHICK_BATTLE_MODE_RING,
    CHICK_BATTLE_MODE_STAGGER,
    CHICK_BATTLE_MODE_EVOLVE,
    CHICK_BATTLE_MODE_ULT,
    CHICK_BATTLE_MODE_VICTORY,
    CHICK_BATTLE_MODE_DEFEAT
} chick_battle_mode_t;

typedef enum {
    CHICK_BATTLE_PAT_ROLL = 0,
    CHICK_BATTLE_PAT_HORN,
    CHICK_BATTLE_PAT_COMBO,
    CHICK_BATTLE_PAT_FEINT,
    CHICK_BATTLE_PAT_FISSURE
} chick_battle_pattern_t;

typedef enum {
    CHICK_BATTLE_STEP_LUNGE_FAST = 0,
    CHICK_BATTLE_STEP_SWEEP_FAST,
    CHICK_BATTLE_STEP_SLAM_SLOW,
    CHICK_BATTLE_STEP_LUNGE_FEINT,
    CHICK_BATTLE_STEP_SWEEP_SLOW,
    CHICK_BATTLE_STEP_SLAM_FAST,
    CHICK_BATTLE_STEP_ROLL,
    CHICK_BATTLE_STEP_FISSURE,
    CHICK_BATTLE_STEP_HORN
} chick_battle_step_t;

typedef enum {
    CHICK_BATTLE_SFX_NONE = 0,
    CHICK_BATTLE_SFX_PARRY,
    CHICK_BATTLE_SFX_PERFECT,
    CHICK_BATTLE_SFX_HIT,
    CHICK_BATTLE_SFX_DANGER,
    CHICK_BATTLE_SFX_STAGGER,
    CHICK_BATTLE_SFX_EVOLVE,
    CHICK_BATTLE_SFX_QTE,
    CHICK_BATTLE_SFX_HEAL,
    CHICK_BATTLE_SFX_CHIRP,
    CHICK_BATTLE_SFX_DODGE,
    CHICK_BATTLE_SFX_WIN,
    CHICK_BATTLE_SFX_LOSE
} chick_battle_sfx_t;

typedef struct {
    chick_battle_mode_t mode;
    int player_hp;
    int boss_hp;
    int posture;
    float energy;          /* 0..3 crystals */
    uint8_t form;          /* 1 or 2 */
    uint8_t turn_count;
    uint8_t last_pattern;
    uint8_t repeat_count;
    chick_battle_pattern_t pattern;
    uint8_t step_idx;
    uint8_t step_total;
    chick_battle_step_t step;
    chick_battle_dir_t expect_dir;
    bool unblockable;
    bool feint;
    bool feint_triggered;
    uint16_t tell_ms;
    uint16_t tell_dur;
    uint16_t ring_ms;
    uint16_t ring_dur;
    uint16_t feint_pause_ms;
    uint16_t gap_ms;
    uint16_t stagger_ms;
    uint8_t stagger_hits;
    uint16_t stagger_cd_ms;
    bool stagger_healed;
    uint16_t evolve_ms;
    uint16_t ult_ms;
    uint8_t qte_seq[3];
    uint8_t qte_index;
    uint8_t qte_hits;
    chick_battle_grade_t last_grade;
    chick_battle_dir_t last_dir;
    uint16_t hitstop_ms;
    uint16_t shake_ms;
    uint8_t shake_px;
    uint16_t flash_ms;
    uint16_t popup_ms;
    char popup[20];
    uint16_t chick_anim_ms;
    uint8_t chick_pose;    /* 0 idle 1 guard 2 attack 3 hurt 4 ult */
    uint8_t beetle_pose;   /* 0 idle 1 windup 2 attack 3 hurt 4 roll */
    int16_t chick_x, chick_y;
    int16_t beetle_x, beetle_y;
    int16_t boulder_x;
    bool boulder_live;
    uint16_t vfx_ms;
    uint8_t vfx_kind;      /* 0 none 1 slash 2 parry */
    chick_battle_sfx_t pending_sfx;
    uint32_t rng;
    uint32_t now_ms;
    bool pointer_down;
    int16_t ptr_x0, ptr_y0, ptr_x, ptr_y;
    bool swipe_fired;
    uint16_t intro_ms;
    uint16_t down_ring_ms;
    chick_battle_mode_t down_mode;
    bool chain_next;
    bool exit_requested;
} chick_battle_t;

void chick_battle_init(chick_battle_t *b, uint32_t seed);
void chick_battle_reset(chick_battle_t *b);
void chick_battle_tick(chick_battle_t *b, uint32_t dt_ms);
void chick_battle_pointer(chick_battle_t *b, bool pressed, int16_t x, int16_t y);

chick_battle_dir_t chick_battle_classify_swipe(int dx, int dy);
chick_battle_grade_t chick_battle_grade_timing(int dt_ms);
bool chick_battle_hit_action_btn(int x, int y);
bool chick_battle_hit_back_btn(int x, int y);
bool chick_battle_hit_retry_btn(int x, int y);
bool chick_battle_wants_exit(const chick_battle_t *b);

/* Test helpers */
void chick_battle_force_pattern(chick_battle_t *b, chick_battle_pattern_t pat);
void chick_battle_force_energy(chick_battle_t *b, float energy);
void chick_battle_force_form(chick_battle_t *b, uint8_t form);
void chick_battle_input_dir(chick_battle_t *b, chick_battle_dir_t dir);
chick_battle_sfx_t chick_battle_take_sfx(chick_battle_t *b);

#ifdef __cplusplus
}
#endif
