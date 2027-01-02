#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chick_battle.h"
#include "chick_battle_pack.h"
#include "chick_pack.h"

static void tick_n(chick_battle_t *b, uint32_t ms)
{
    while (ms) {
        uint32_t step = ms > 33u ? 33u : ms;
        chick_battle_tick(b, step);
        ms -= step;
    }
}

static void skip_intro(chick_battle_t *b)
{
    tick_n(b, 900);
    tick_n(b, 450);
}

static void test_gestures(void)
{
    assert(chick_battle_classify_swipe(2, 1) == CHICK_BATTLE_DIR_RIGHT);
    assert(chick_battle_classify_swipe(0, -30) == CHICK_BATTLE_DIR_UP);
    assert(chick_battle_classify_swipe(-32, 2) == CHICK_BATTLE_DIR_LEFT);
    assert(chick_battle_classify_swipe(1, 34) == CHICK_BATTLE_DIR_DOWN);
    assert(chick_battle_classify_swipe(24, 22) == CHICK_BATTLE_DIR_NONE);
    assert(chick_battle_hit_action_btn(270, 440));
    assert(!chick_battle_hit_action_btn(10, 10));
    assert(chick_battle_hit_back_btn(40, 40));
    assert(chick_battle_hit_retry_btn(150, 440));
    printf("[PASS] gesture classify + button hit-test\n");
}

static void test_timing_windows(void)
{
    assert(chick_battle_grade_timing(0) == CHICK_BATTLE_GRADE_PERFECT);
    assert(chick_battle_grade_timing(CHICK_BATTLE_PERFECT_MS) == CHICK_BATTLE_GRADE_PERFECT);
    assert(chick_battle_grade_timing(-(CHICK_BATTLE_PERFECT_MS)) == CHICK_BATTLE_GRADE_PERFECT);
    assert(chick_battle_grade_timing(CHICK_BATTLE_PERFECT_MS + 1) == CHICK_BATTLE_GRADE_GOOD);
    assert(chick_battle_grade_timing(CHICK_BATTLE_GOOD_MS) == CHICK_BATTLE_GRADE_GOOD);
    assert(chick_battle_grade_timing(CHICK_BATTLE_GOOD_MS + 1) == CHICK_BATTLE_GRADE_MISS);
    assert(chick_battle_grade_timing(-(CHICK_BATTLE_GOOD_MS + 1)) == CHICK_BATTLE_GRADE_EARLY);
    assert(CHICK_BATTLE_LATENCY_MS == 40);
    assert(CHICK_BATTLE_PERFECT_MS == 145);
    assert(CHICK_BATTLE_GOOD_MS == 240);
    printf("[PASS] latency-compensated PERFECT/GOOD/MISS windows\n");
}

static void wait_ring_center(chick_battle_t *b)
{
    int guard = 0;
    while (b->mode == CHICK_BATTLE_MODE_GAP && guard++ < 80) tick_n(b, 33);
    while (b->mode == CHICK_BATTLE_MODE_TELL && guard++ < 80) tick_n(b, 33);
    while (b->mode == CHICK_BATTLE_MODE_RING && b->ring_ms + 16 < b->ring_dur && guard++ < 200)
        tick_n(b, 16);
}

static void test_opening_and_parry(void)
{
    chick_battle_t b;
    chick_battle_init(&b, 1);
    skip_intro(&b);
    assert(b.mode == CHICK_BATTLE_MODE_TELL || b.mode == CHICK_BATTLE_MODE_RING);
    assert(b.pattern == CHICK_BATTLE_PAT_ROLL);
    assert(b.expect_dir == CHICK_BATTLE_DIR_UP);
    wait_ring_center(&b);
    chick_battle_input_dir(&b, CHICK_BATTLE_DIR_UP);
    assert(b.last_grade == CHICK_BATTLE_GRADE_PERFECT || b.last_grade == CHICK_BATTLE_GRADE_GOOD);
    assert(b.energy >= 0.5f);
    printf("[PASS] opening boulder roll + jump parry\n");
}

static void test_red_dodge_and_miss(void)
{
    chick_battle_t b;
    chick_battle_init(&b, 2);
    skip_intro(&b);
    chick_battle_force_pattern(&b, CHICK_BATTLE_PAT_FISSURE);
    wait_ring_center(&b);
    int hp = b.player_hp;
    chick_battle_input_dir(&b, CHICK_BATTLE_DIR_RIGHT);
    assert(b.player_hp < hp);
    chick_battle_force_pattern(&b, CHICK_BATTLE_PAT_FISSURE);
    wait_ring_center(&b);
    hp = b.player_hp;
    chick_battle_input_dir(&b, CHICK_BATTLE_DIR_LEFT);
    assert(b.player_hp == hp);
    printf("[PASS] red fissure requires left dodge\n");
}

static void test_combo_and_feint(void)
{
    chick_battle_t b;
    chick_battle_init(&b, 3);
    skip_intro(&b);
    chick_battle_force_pattern(&b, CHICK_BATTLE_PAT_COMBO);
    assert(b.step_total == 3);
    wait_ring_center(&b);
    chick_battle_input_dir(&b, CHICK_BATTLE_DIR_RIGHT);
    tick_n(&b, 250);
    assert(b.step_idx == 1);
    wait_ring_center(&b);
    chick_battle_input_dir(&b, CHICK_BATTLE_DIR_UP);
    tick_n(&b, 250);
    assert(b.step_idx == 2);
    wait_ring_center(&b);
    chick_battle_input_dir(&b, CHICK_BATTLE_DIR_DOWN);

    b.boss_hp = 100;
    chick_battle_force_pattern(&b, CHICK_BATTLE_PAT_FEINT);
    assert(b.feint);
    while (b.mode == CHICK_BATTLE_MODE_TELL) tick_n(&b, 20);
    while (b.mode == CHICK_BATTLE_MODE_RING && !b.feint_triggered) tick_n(&b, 16);
    assert(b.feint_pause_ms > 0 || b.feint_triggered);
    printf("[PASS] 3-hit combo directions + half-HP feint pause\n");
}

static void break_posture(chick_battle_t *b)
{
    b->posture = 1;
    chick_battle_force_pattern(b, CHICK_BATTLE_PAT_HORN);
    wait_ring_center(b);
    chick_battle_input_dir(b, CHICK_BATTLE_DIR_RIGHT);
}

static void test_stagger_heal_and_punish(void)
{
    chick_battle_t b;
    chick_battle_init(&b, 4);
    skip_intro(&b);
    b.player_hp = 40;
    break_posture(&b);
    assert(b.mode == CHICK_BATTLE_MODE_STAGGER);
    chick_battle_input_dir(&b, CHICK_BATTLE_DIR_DOWN);
    assert(b.player_hp == 56);
    assert(b.mode != CHICK_BATTLE_MODE_STAGGER);

    chick_battle_init(&b, 5);
    skip_intro(&b);
    break_posture(&b);
    int hp = b.boss_hp;
    for (int i = 0; i < 5; ++i) {
        chick_battle_input_dir(&b, CHICK_BATTLE_DIR_RIGHT);
        tick_n(&b, 150);
    }
    assert(b.boss_hp < hp);
    printf("[PASS] 2.2s stagger heal +16 vs tap punish\n");
}

static void test_evolve_stage2_ult_and_retry(void)
{
    chick_battle_t b;
    chick_battle_init(&b, 6);
    skip_intro(&b);
    chick_battle_force_energy(&b, 3.0f);
    int posture = b.posture;
    chick_battle_pointer(&b, true, 280, 450);
    chick_battle_pointer(&b, false, 280, 450);
    assert(b.mode == CHICK_BATTLE_MODE_EVOLVE);
    tick_n(&b, 950);
    assert(b.form == 2);
    assert(b.energy >= 2.9f);
    assert(b.posture == posture - 1 || b.mode == CHICK_BATTLE_MODE_STAGGER);

    chick_battle_force_energy(&b, 1.5f);
    chick_battle_force_pattern(&b, CHICK_BATTLE_PAT_HORN);
    wait_ring_center(&b);
    float energy = b.energy;
    chick_battle_input_dir(&b, CHICK_BATTLE_DIR_RIGHT);
    assert(b.last_grade == CHICK_BATTLE_GRADE_PERFECT || b.last_grade == CHICK_BATTLE_GRADE_GOOD);
    if (b.last_grade == CHICK_BATTLE_GRADE_PERFECT)
        assert(b.energy + 0.01f >= energy); /* +1 then -0.5 turn drain */
    else
        assert(b.energy + 0.01f >= energy - 0.5f);

    tick_n(&b, 800);
    float before = b.energy;
    if (b.mode == CHICK_BATTLE_MODE_GAP) tick_n(&b, 700);
    if (b.form == 2) assert(b.energy <= before);

    chick_battle_force_form(&b, 2);
    chick_battle_force_energy(&b, 2.0f);
    if (b.mode == CHICK_BATTLE_MODE_STAGGER) tick_n(&b, 2300);
    chick_battle_pointer(&b, true, 280, 450);
    chick_battle_pointer(&b, false, 280, 450);
    assert(b.mode == CHICK_BATTLE_MODE_ULT);
    for (int i = 0; i < 3; ++i) {
        chick_battle_input_dir(&b, (chick_battle_dir_t)b.qte_seq[i]);
    }
    assert(b.form == 1);
    assert(b.energy < 0.1f);

    b.player_hp = 0;
    b.mode = CHICK_BATTLE_MODE_DEFEAT;
    chick_battle_pointer(&b, true, 150, 440);
    chick_battle_pointer(&b, false, 150, 440);
    assert(b.player_hp == CHICK_BATTLE_PLAYER_HP);
    assert(b.boss_hp == CHICK_BATTLE_BOSS_HP);
    printf("[PASS] evolve knockback, stage2 refill/decay, QTE return, defeat retry\n");
}

static void test_pack_roundtrip_and_lifecycle(void)
{
    FILE *fp = fopen("firmware/assets_vec/battle_stage1.bin", "rb");
    assert(fp);
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    uint8_t *blob = (uint8_t *)malloc((size_t)sz);
    assert(blob && fread(blob, 1, (size_t)sz, fp) == (size_t)sz);
    fclose(fp);

    chick_battle_pack_t pack;
    assert(chick_battle_pack_init(&pack, blob, (size_t)sz));
    chick_battle_assets_t assets;
    memset(&assets, 0, sizeof(assets));
    assert(chick_battle_assets_resident_bytes(&assets) == 0);
    assert(chick_battle_assets_load(&assets, &pack));
    assert(assets.loaded);
    size_t resident = chick_battle_assets_resident_bytes(&assets);
    assert(resident > 1000000u);
    assert(resident < 2u * 1024u * 1024u);
    assert(assets.bg_baked != NULL);
    assert(assets.bg_bytes == (size_t)CHICK_BATTLE_W * (size_t)CHICK_BATTLE_H * 2u);

    uint16_t c;
    uint8_t a;
    const chick_battle_sheet_t *s1 = chick_battle_assets_get_sheet(&assets, CHICK_BATTLE_SHEET_S1_IDLE);
    assert(s1 != NULL);
    bool any = false;
    for (int y = 20; y < 140 && !any; y += 7) {
        for (int x = 20; x < 140 && !any; x += 7) {
            if (chick_battle_sheet_sample(s1, 0, x, y, &c, &a) && a > 0)
                any = true;
        }
    }
    assert(any);
    /* On-demand slot switch across all 4 slots must keep resident bytes constant */
    assert(chick_battle_assets_get_sheet(&assets, CHICK_BATTLE_SHEET_S2_ULT) != NULL);
    assert(chick_battle_assets_get_sheet(&assets, CHICK_BATTLE_SHEET_BEETLE_IDLE) != NULL);
    assert(chick_battle_assets_get_sheet(&assets, CHICK_BATTLE_SHEET_BEETLE_ROLL) != NULL);
    assert(chick_battle_assets_get_sheet(&assets, CHICK_BATTLE_SHEET_VFX_PARRY) != NULL);
    assert(chick_battle_assets_resident_bytes(&assets) == resident);
    chick_battle_assets_free(&assets);
    assert(!assets.loaded);
    assert(chick_battle_assets_resident_bytes(&assets) == 0);
    free(blob);
    printf("[PASS] battle pack decode/roundtrip + PSRAM alloc/free lifecycle (%zu bytes)\n", resident);
}

int main(void)
{
    test_gestures();
    test_timing_windows();
    test_opening_and_parry();
    test_red_dodge_and_miss();
    test_combo_and_feint();
    test_stagger_heal_and_punish();
    test_evolve_stage2_ult_and_retry();
    test_pack_roundtrip_and_lifecycle();
    printf("ALL BATTLE HOST TESTS PASSED\n");
    return 0;
}
