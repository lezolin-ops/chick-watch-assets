#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "chick_pack.h"
#include "chick_peck_dust.h"
#include "chick_touch.h"
#include "chick_fsm.h"
#include "chick_turn.h"
#include "chick_catch.h"
#include "chick_feed.h"
#include "chick_store.h"
#include "chick_sfx.h"
#define FB ((uint8_t *)chick_player_front_buffer(&pl))

static double now_ms_wall(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static void test_pack_and_decoder(void)
{
    FILE *fp = fopen("firmware/assets_vec/chick_alpha_assets.bin", "rb");
    assert(fp != NULL);
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    assert(sz > 0);

    uint8_t *blob = (uint8_t *)malloc((size_t)sz);
    assert(blob != NULL);
    assert(fread(blob, 1, (size_t)sz, fp) == (size_t)sz);
    fclose(fp);

    chick_pack_t pack;
    assert(chick_pack_init(&pack, blob, (size_t)sz));
    assert(pack.hdr->clip_count == CHICK_CLIP_COUNT);

    uint8_t *idx_buf = (uint8_t *)malloc(pack.hdr->max_frame_px);
    size_t fb_bytes = (size_t)pack.hdr->max_frame_px * 3u;
    uint8_t *rgb_buf = (uint8_t *)malloc(fb_bytes);
    uint8_t *rgb_buf1 = (uint8_t *)malloc(fb_bytes);
    uint8_t *rle_buf = (uint8_t *)malloc(pack.hdr->max_rle_buf);
    assert(idx_buf && rgb_buf && rgb_buf1 && rle_buf);
    assert(pack.hdr->version == 3);

    chick_player_t pl;
    assert(chick_player_init(&pl, &pack, idx_buf, pack.hdr->max_frame_px,
                             rgb_buf, rgb_buf1, rle_buf, pack.hdr->max_rle_buf));

    /* 1. Decode every frame of all 13 clips and measure host decode time */
    uint32_t total_frames = 0;
    double t0 = now_ms_wall();
    for (int cid = 0; cid < CHICK_CLIP_COUNT; ++cid) {
        const chick_clip_meta_t *cm = chick_pack_get_clip(&pack, (chick_clip_id_t)cid);
        assert(cm != NULL);
        assert(chick_player_play_clip(&pl, (chick_clip_id_t)cid, 1.0f, false));
        total_frames++;
        for (uint16_t f = 1; f < cm->frame_count; ++f) {
            assert(chick_player_decode_frame(&pl, f));
            total_frames++;
        }
    }
    double elapsed_ms = now_ms_wall() - t0;
    printf("[HOST-BENCH] Decoded %u frames across 13 clips in %.2f ms (avg %.3f ms/frame on host; NOT on-device)\n",
           total_frames, elapsed_ms, elapsed_ms / (double)total_frames);

    /* 2. Exact horizontal mirror check: walk_left[f] == fliplr(walk_right[f]) for all 56 frames */
    const chick_clip_meta_t *wr = chick_pack_get_clip(&pack, CHICK_CLIP_WALK_RIGHT);
    const chick_clip_meta_t *wl = chick_pack_get_clip(&pack, CHICK_CLIP_WALK_LEFT);
    assert(wr->crop_w == wl->crop_w && wr->crop_h == wl->crop_h && wr->frame_count == wl->frame_count);
    assert(wl->crop_x == CHICK_SRC_CANVAS_W - (wr->crop_x + wr->crop_w));
    size_t wsz = (size_t)wr->crop_w * wr->crop_h * 3u;
    uint8_t *right_copy = (uint8_t *)malloc(wsz);
    assert(right_copy != NULL);
    unsigned transparent_seen = 0, opaque_seen = 0;
    for (uint16_t f = 0; f < wr->frame_count; ++f) {
        assert(chick_player_play_clip(&pl, CHICK_CLIP_WALK_RIGHT, 1.0f, true));
        assert(chick_player_decode_frame(&pl, f));
        memcpy(right_copy, FB, wsz);

        assert(chick_player_play_clip(&pl, CHICK_CLIP_WALK_LEFT, 1.0f, true));
        assert(chick_player_decode_frame(&pl, f));
        size_t csz = (size_t)wr->crop_w * wr->crop_h * 2u;
        for (uint16_t y = 0; y < wr->crop_h; ++y) {
            for (uint16_t x = 0; x < wr->crop_w; ++x) {
                size_t li = (size_t)y * wr->crop_w + x;
                size_t ri = (size_t)y * wr->crop_w + (wr->crop_w - 1u - x);
                assert(FB[li * 2] == right_copy[ri * 2] && FB[li * 2 + 1] == right_copy[ri * 2 + 1]);
                assert(FB[csz + li] == right_copy[csz + ri]);
                if (right_copy[csz + ri] == 0) transparent_seen++;
                if (right_copy[csz + ri] == 255) opaque_seen++;
            }
        }
    }
    assert(transparent_seen > 0 && opaque_seen > 0);
    free(right_copy);
    printf("[PASS] walk_left exact horizontal mirror verified across all %u frames (0 pixel diff)\n", wr->frame_count);

    for (int id=CHICK_CLIP_PECK_RIGHT; id<=CHICK_CLIP_PECK_LEFT; ++id) {
        const chick_clip_meta_t *m=chick_pack_get_clip(&pack,id);
        assert(m->frame_count==366 && m->seg_count==10 && m->frame_ms==40);
        for (int k=0;k<m->seg_count;k++) {
            const chick_segment_t *seg=chick_pack_get_segment(&pack,id,k);
            assert(chick_player_play_segment(&pl,id,k,1,false));
            assert(pl.current_frame==seg->start_frame);
            chick_player_tick(&pl,seg->frame_count*40);
            assert(pl.finished && pl.current_frame==seg->start_frame+seg->frame_count-1);
        }
        assert(chick_player_play_clip(&pl,id,1,false));
        for(int frame=0;frame<m->frame_count;frame++) {
            assert(chick_player_decode_frame(&pl,frame));
            const uint8_t *alpha=FB+2*m->crop_w*m->crop_h;
            for(int row=0;row<m->crop_h;row++) {
                int reach=0;
                for(int col=0;col<m->crop_w;col++) {
                    if(alpha[row*m->crop_w+col]<32) continue;
                    int dx=abs(m->crop_x+col-124);
                    if(dx>reach) reach=dx;
                }
                if(!reach) continue;
                for(int gy=340;gy<=446;gy++) {
                    float scale=chick_meadow_scale(gy);
                    int x=chick_meadow_margin(gy)-(int)ceilf(scale*reach)-2;
                    int y=gy+(int)ceilf(scale*(m->crop_y+row-255))+2;
                    assert(x>=8 && y>=201 && y<=494);
                    if(x<111 && y>391) assert((111-x)*(111-x)+(y-391)*(y-391)<=103*103);
                }
            }
        }
    }
    puts("[PASS] Both peck clips clear clock and rounded mask at all meadow depths");

    for (int id=CHICK_CLIP_PECK_RIGHT; id<=CHICK_CLIP_PECK_LEFT; ++id) {
        const chick_clip_meta_t *m=chick_pack_get_clip(&pack,id);
        int area=m->crop_w*m->crop_h;
        uint8_t *clean=malloc(3*area);
        assert(clean && chick_player_play_clip(&pl,id,1,false));
        int hits[2]={0};
        for(int frame=0;frame<45;frame++) {
            assert(chick_player_decode_frame(&pl,frame));
            memcpy(clean,FB,3*area);
            int trials=(frame==16 || frame==28) ? 100 : 1;
            for(int seed=1;seed<=trials;seed++) {
                memcpy(FB,clean,3*area);
                chick_peck_dust(&pl,seed);
                int changed=0;
                for(int i=0;i<area;i++) {
                    if(clean[2*area+i]==FB[2*area+i]) continue;
                    int x=i%m->crop_w+m->crop_x, y=i/m->crop_w+m->crop_y;
                    if(id==CHICK_CLIP_PECK_LEFT) x=m->src_w-1-x;
                    assert(!clean[2*area+i] && x>=177 && x<=216 && y>=247 && y<=254);
                    assert((frame>=14 && frame<=20) || (frame>=26 && frame<=32));
                    changed++;
                }
                assert(changed<=3);
                if(trials>1 && changed) hits[frame==28]++;
            }
        }
        assert(hits[0]<100 && hits[0]>hits[1] && hits[1]>0);
        free(clean);
        printf("[PASS] Peck debris clip %d: %d/100 first, %d/100 second, no residue outside impacts\n",
               id,hits[0],hits[1]);
    }

    chick_turn_t turn={0};
    chick_anim_cmd_t goal={.clip_id=CHICK_CLIP_WALK_LEFT,.speed=1,.loop=true};
    assert(chick_turn_queue(&turn,&pl,goal));
    for(int i=1;i<=8;i++) {
        assert(chick_turn_step(&turn,&pl,false));
        assert(turn.pose==-i);
    }
    assert(!turn.active && pl.clip_id==CHICK_CLIP_WALK_LEFT);
    goal.clip_id=CHICK_CLIP_PECK_LEFT;
    assert(!chick_turn_queue(&turn,&pl,goal));
    goal.clip_id=CHICK_CLIP_WALK_RIGHT;
    assert(chick_turn_queue(&turn,&pl,goal));
    for(int i=-7;i<=8;i++) {
        assert(chick_turn_step(&turn,&pl,false));
        assert(turn.pose==i);
    }
    assert(!turn.active && pl.clip_id==CHICK_CLIP_WALK_RIGHT);
    goal.clip_id=CHICK_CLIP_WALK_LEFT;
    assert(chick_turn_queue(&turn,&pl,goal));
    for(int i=0;i<5;i++) assert(chick_turn_step(&turn,&pl,false));
    goal.clip_id=CHICK_CLIP_PROUD; goal.loop=false;
    assert(chick_turn_queue(&turn,&pl,goal));
    assert(chick_turn_step(&turn,&pl,true) && turn.pose==1);
    assert(chick_turn_step(&turn,&pl,true) && !turn.active && pl.clip_id==CHICK_CLIP_PROUD);
    for(int frame=8;frame<36;frame++) {
        turn.pose=8;
        assert(chick_player_play_segment(&pl,CHICK_CLIP_PECK_RIGHT,0,1,false));
        assert(chick_player_decode_frame(&pl,frame));
        assert(chick_turn_queue(&turn,&pl,goal));
        assert(chick_turn_step(&turn,&pl,true) && pl.current_frame>=28 && pl.current_frame<=37);
        for(int i=0;turn.active && i<8;i++) assert(chick_turn_step(&turn,&pl,true));
        assert(!turn.active && pl.clip_id==CHICK_CLIP_PROUD);
    }
    puts("[PASS] Mid-peck interruption raises head before facing front");
    puts("[PASS] Profile turns, same-side continuation, reversal and tap retarget");

    /* 3. vec_sit_sleep 3-segment independent playback & f36==f84 seamless loop */
    const chick_clip_meta_t *ss = chick_pack_get_clip(&pack, CHICK_CLIP_SIT_SLEEP);
    assert(ss->seg_count == 3);
    const chick_segment_t *s0 = chick_pack_get_segment(&pack, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_DOWN);
    const chick_segment_t *s1 = chick_pack_get_segment(&pack, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_LOOP);
    const chick_segment_t *s2 = chick_pack_get_segment(&pack, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_UP);
    assert(s0->start_frame == 0 && s0->frame_count == 36);
    assert(s1->start_frame == 36 && s1->frame_count == 48 && s1->loopable == 1);
    assert(s2->start_frame == 84 && s2->frame_count == 36);

    uint8_t *f36_copy = (uint8_t *)malloc((size_t)ss->crop_w * ss->crop_h * 3u);
    assert(chick_player_play_segment(&pl, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_LOOP, 1.0f, true));
    assert(pl.current_frame == 36);
    memcpy(f36_copy, FB, (size_t)ss->crop_w * ss->crop_h * 3u);
    /* Tick 48 frames (48 * 40ms) -> must wrap cleanly back to f36 */
    for (int i = 0; i < 48; ++i) {
        assert(chick_player_tick(&pl, 40));
    }
    assert(pl.current_frame == 36);
    assert(memcmp(f36_copy, FB, (size_t)ss->crop_w * ss->crop_h * 3u) == 0);
    /* Independent start of seg 2 (f84) must be pixel-identical to f36 */
    assert(chick_player_play_segment(&pl, CHICK_CLIP_SIT_SLEEP, CHICK_SIT_SEG_UP, 1.0f, false));
    assert(pl.current_frame == 84);
    assert(memcmp(f36_copy, FB, (size_t)ss->crop_w * ss->crop_h * 3u) == 0);
    free(f36_copy);
    printf("[PASS] vec_sit_sleep 3-segment split & f36==f84 seamless loop verified\n");

    /* 4. Variable speed 0.8x and 1.5x */
    assert(chick_player_play_clip(&pl, CHICK_CLIP_WALK_RIGHT, 1.5f, true));
    /* At 1.5x, 80ms = 120ms effective = +3 frames */
    assert(chick_player_tick(&pl, 80));
    assert(pl.current_frame == 3);
    assert(chick_player_play_clip(&pl, CHICK_CLIP_WALK_RIGHT, 0.8f, true));
    /* At 0.8x, 40ms = 32ms effective (<40ms -> no advance), +10ms = 40ms -> +1 frame */
    assert(!chick_player_tick(&pl, 40));
    assert(chick_player_tick(&pl, 10));
    assert(pl.current_frame == 1);
    printf("[PASS] Variable speed scaling (0.8x..1.5x) verified\n");

    /* 5. Ground-line alignment across all clips */
    for (int cid = 0; cid < CHICK_CLIP_COUNT; ++cid) {
        const chick_clip_meta_t *cm = chick_pack_get_clip(&pack, (chick_clip_id_t)cid);
        int16_t sx, sy;
        chick_pack_screen_pos(cm, CHICK_DEFAULT_X, CHICK_DEFAULT_GROUND_Y, &sx, &sy);
        /* Every clip's ground y in screen coords: sy + (370 - crop_y) == CHICK_DEFAULT_GROUND_Y */
        assert(sy + (CHICK_SRC_GROUND_Y - (int16_t)cm->crop_y) == CHICK_DEFAULT_GROUND_Y);
    }
    printf("[PASS] Ground-line alignment (scaled ground line -> screen y=%d) verified across all 13 clips\n", CHICK_DEFAULT_GROUND_Y);

    free(idx_buf);
    free(rgb_buf);
    free(rgb_buf1);
    free(rle_buf);
    free(blob);
}

static void test_touch_and_fsm(void)
{
    chick_touch_t tc;
    chick_fsm_t fsm;
    chick_anim_cmd_t cmd;
    chick_touch_init(&tc);
    chick_fsm_init(&fsm, 0, 12, 42);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_IDLE_LIFE);
    chick_rect_t hb = chick_fsm_get_hit_box(&fsm);

    /* 1. Debounce: touch < 40ms ignored */
    chick_gesture_event_t ev = chick_touch_update(&tc, true, 205, 300, 100, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);
    ev = chick_touch_update(&tc, false, 205, 300, 135, &hb); /* 35ms */
    assert(ev.type == CHICK_GESTURE_NONE);

    /* 2. Edge guard: within 16px of border ignored */
    ev = chick_touch_update(&tc, true, 10, 250, 200, &hb);
    ev = chick_touch_update(&tc, false, 10, 250, 300, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);
    ev = chick_touch_update(&tc, true, 400, 250, 400, &hb);
    ev = chick_touch_update(&tc, false, 400, 250, 500, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);
    printf("[PASS] Touch debounce (<40ms) and edge guard (<16px) verified\n");

    /* 3. Single tap chick: rotate happy/shy/proud, NEVER 3 times in a row */
    chick_clip_id_t prev1 = CHICK_CLIP_COUNT, prev2 = CHICK_CLIP_COUNT;
    uint32_t t = 2000;
    for (int i = 0; i < 200; ++i) {
        /* Space taps by 2000ms so multi-tap doesn't trigger */
        t += 2000;
        chick_touch_update(&tc, true, 205, 300, t, &hb);
        ev = chick_touch_update(&tc, false, 205, 300, t + 60, &hb);
        assert(ev.type == CHICK_GESTURE_TAP_CHICK);
        chick_fsm_on_gesture(&fsm, &ev, t + 60);
        assert(chick_fsm_take_anim_cmd(&fsm, &cmd));
        assert(cmd.clip_id == CHICK_CLIP_HAPPY || cmd.clip_id == CHICK_CLIP_SHY || cmd.clip_id == CHICK_CLIP_PROUD);
        assert(!(cmd.clip_id == prev1 && cmd.clip_id == prev2));
        prev2 = prev1;
        prev1 = cmd.clip_id;
        chick_fsm_tick(&fsm, 40, t + 100, true); /* finish clip -> back to idle */
        assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_IDLE_LIFE);
    }
    printf("[PASS] Tap chick rotation (200 taps, never 3 identical in a row) verified\n");

    /* 4. Multi-tap >= 4 within 1.5s -> ANGRY; tap/empty cannot interrupt ANGRY; ONLY long-press softens */
    t += 5000;
    for (int k = 0; k < 4; ++k) {
        chick_touch_update(&tc, true, 205, 300, t + k * 250u, &hb);
        ev = chick_touch_update(&tc, false, 205, 300, t + k * 250u + 60u, &hb);
        chick_fsm_on_gesture(&fsm, &ev, t + k * 250u + 60u);
    }
    assert(ev.type == CHICK_GESTURE_MULTI_TAP_ANGRY);
    assert(fsm.state == CHICK_STATE_ANGRY);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_ANGRY);

    /* Try interrupting ANGRY with single tap or empty tap -> must be ignored */
    chick_gesture_event_t tap_ev = { CHICK_GESTURE_TAP_CHICK, 205, 300 };
    chick_fsm_on_gesture(&fsm, &tap_ev, t + 1100);
    assert(fsm.state == CHICK_STATE_ANGRY);
    chick_gesture_event_t empty_ev = { CHICK_GESTURE_TAP_EMPTY, 120, 100 };
    chick_fsm_on_gesture(&fsm, &empty_ev, t + 1200);
    assert(fsm.state == CHICK_STATE_ANGRY);

    /* Long-press >= 0.8s during ANGRY -> immediately softens to shy/happy */
    chick_touch_update(&tc, true, 205, 300, t + 1300, &hb);
    ev = chick_touch_update(&tc, true, 205, 300, t + 2100, &hb);
    assert(ev.type == CHICK_GESTURE_LONG_PRESS_START);
    chick_fsm_on_gesture(&fsm, &ev, t + 2100);
    assert(fsm.state == CHICK_STATE_SOOTHE_REACT);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd));
    assert(cmd.clip_id == CHICK_CLIP_SHY || cmd.clip_id == CHICK_CLIP_HAPPY);
    ev = chick_touch_update(&tc, false, 205, 300, t + 2200, &hb);
    assert(ev.type == CHICK_GESTURE_LONG_PRESS_END);
    chick_fsm_on_gesture(&fsm, &ev, t + 2200);
    chick_fsm_tick(&fsm, 40, t + 2240, true);
    assert(fsm.state == CHICK_STATE_IDLE);
    printf("[PASS] Multi-tap ANGRY + priority lock + long-press soothe verified\n");

    /* 5. Normal long-press -> SIT_DOWN -> SIT_LOOP -> release + 1.5s -> SIT_UP -> IDLE */
    t += 5000;
    chick_touch_update(&tc, true, 205, 300, t, &hb);
    ev = chick_touch_update(&tc, true, 205, 300, t + 850, &hb);
    assert(ev.type == CHICK_GESTURE_LONG_PRESS_START);
    chick_fsm_on_gesture(&fsm, &ev, t + 850);
    assert(fsm.state == CHICK_STATE_SIT_DOWN);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_SIT_SLEEP && cmd.seg_idx == CHICK_SIT_SEG_DOWN);
    chick_fsm_tick(&fsm, 40, t + 1000, true); /* sit_down finishes -> sit_loop */
    assert(fsm.state == CHICK_STATE_SIT_LOOP);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.seg_idx == CHICK_SIT_SEG_LOOP && cmd.loop);
    ev = chick_touch_update(&tc, false, 205, 300, t + 2000, &hb);
    chick_fsm_on_gesture(&fsm, &ev, t + 2000);
    chick_fsm_tick(&fsm, 500, t + 2500, false); /* 0.5s < 1.5s -> still looping */
    assert(fsm.state == CHICK_STATE_SIT_LOOP);
    chick_fsm_tick(&fsm, 1000, t + 3500, false); /* 1.5s reached -> SIT_UP */
    assert(fsm.state == CHICK_STATE_SIT_UP);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.seg_idx == CHICK_SIT_SEG_UP && !cmd.loop);
    chick_fsm_tick(&fsm, 40, t + 4500, true);
    assert(fsm.state == CHICK_STATE_IDLE);
    printf("[PASS] Long-press sit_sleep (down -> loop -> 1.5s after release -> up -> idle) verified\n");

    /* 6. Tap empty safe area (left) -> walk_left at 1.4x -> arrive -> happy/proud */
    t += 5000;
    chick_touch_update(&tc, true, 120, 300, t, &hb); /* outside chick hit box; far meadow */
    ev = chick_touch_update(&tc, false, 120, 300, t + 70, &hb);
    assert(ev.type == CHICK_GESTURE_TAP_EMPTY);
    chick_fsm_on_gesture(&fsm, &ev, t + 70);
    assert(fsm.state == CHICK_STATE_CALL_WALK);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_WALK_LEFT && fabsf(cmd.speed - 1.4f) < 0.01f);
    for (int step = 0; step < 50 && fsm.state == CHICK_STATE_CALL_WALK; ++step) {
        t += 50;
        chick_fsm_tick(&fsm, 50, t, false);
    }
    assert(fsm.state == CHICK_STATE_CALL_ARRIVE);
    assert(fabsf(fsm.pet_x - 120) < 1.0f && fsm.ground_y == CHICK_FAR_Y);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && (cmd.clip_id == CHICK_CLIP_HAPPY || cmd.clip_id == CHICK_CLIP_PROUD));
    chick_fsm_tick(&fsm, 40, t + 40, true);
    assert(fsm.state == CHICK_STATE_IDLE);
    printf("[PASS] Tap empty safe area (walk_left 1.4x -> move to far x=120 -> celebrate) verified\n");

    /* 7. Night mode (23:30) starts in sit_sleep loop; tap while sleeping plays surprise first */
    chick_fsm_init(&fsm, 0, 23, 99);
    assert(fsm.state == CHICK_STATE_SIT_LOOP);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_SIT_SLEEP && cmd.seg_idx == CHICK_SIT_SEG_LOOP);
    chick_fsm_on_gesture(&fsm, &tap_ev, 500);
    assert(fsm.state == CHICK_STATE_SURPRISE_WAKE);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_SURPRISE);
    printf("[PASS] Night sit_sleep & tap-to-surprise wake verified\n");

    /* 8. Autonomous wander after initial pause stays inside meadow at 0.8x..1.0x */
    chick_fsm_init(&fsm, 0, 14, 12345);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_tick(&fsm, 36000, 36000, false);
    assert(fsm.state == CHICK_STATE_AUTO_WALK);
    assert(CHICK_SAFE_X_MIN == 130 && CHICK_SAFE_X_MAX == 280);
    assert(fsm.target_x >= chick_meadow_margin(fsm.target_y) && fsm.target_x <= CHICK_SCREEN_W - chick_meadow_margin(fsm.target_y));
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd));
    assert((cmd.clip_id == CHICK_CLIP_WALK_LEFT || cmd.clip_id == CHICK_CLIP_WALK_RIGHT) && cmd.speed >= 0.8f && cmd.speed <= 1.0f);
    printf("[PASS] Autonomous wander inside meadow at 0.8x..1.0x verified\n");
}


static void apply_cmd_to_player(chick_player_t *pl, const chick_anim_cmd_t *cmd)
{
    /* Mirrors main.c / sim apply_pending_anim(). */
    if (cmd->speed_only) {
        chick_player_set_speed(pl, cmd->speed);
        return;
    }
    assert(chick_player_play_segment(pl, cmd->clip_id, cmd->seg_idx, cmd->speed, cmd->loop));
}

static void test_feel_refinements(void)
{
    FILE *fp = fopen("firmware/assets_vec/chick_alpha_assets.bin", "rb");
    assert(fp != NULL);
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    uint8_t *blob = (uint8_t *)malloc((size_t)sz);
    assert(blob && fread(blob, 1, (size_t)sz, fp) == (size_t)sz);
    fclose(fp);
    chick_pack_t pack;
    assert(chick_pack_init(&pack, blob, (size_t)sz));
    uint8_t *idx_buf = (uint8_t *)malloc(pack.hdr->max_frame_px);
    size_t fb_bytes = (size_t)pack.hdr->max_frame_px * 3u;
    uint8_t *rgb_buf = (uint8_t *)malloc(fb_bytes);
    uint8_t *rgb_buf1 = (uint8_t *)malloc(fb_bytes);
    uint8_t *rle_buf = (uint8_t *)malloc(pack.hdr->max_rle_buf);
    chick_player_t pl;
    assert(chick_player_init(&pl, &pack, idx_buf, pack.hdr->max_frame_px, rgb_buf, rgb_buf1, rle_buf, pack.hdr->max_rle_buf));

    chick_touch_t tc;
    chick_fsm_t fsm;
    chick_anim_cmd_t cmd;
    chick_gesture_event_t ev;
    chick_touch_init(&tc);
    chick_fsm_init(&fsm, 0, 12, 7);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd));
    apply_cmd_to_player(&pl, &cmd);
    chick_rect_t hb = chick_fsm_get_hit_box(&fsm);

    /* 9a. Rapid taps during TAP_REACT keep the clip (no restart) and bump speed to 1.15x */
    uint32_t t = 1000;
    chick_touch_update(&tc, true, 205, 300, t, &hb);
    ev = chick_touch_update(&tc, false, 205, 300, t + 60, &hb);
    assert(ev.type == CHICK_GESTURE_TAP_CHICK);
    chick_fsm_on_gesture(&fsm, &ev, t + 60);
    assert(fsm.state == CHICK_STATE_TAP_REACT);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && !cmd.speed_only);
    apply_cmd_to_player(&pl, &cmd);
    chick_clip_id_t react_clip = pl.clip_id;
    assert(react_clip == CHICK_CLIP_HAPPY || react_clip == CHICK_CLIP_SHY || react_clip == CHICK_CLIP_PROUD);
    assert(fabsf(pl.speed - 1.0f) < 0.001f);
    /* Let the reaction advance to frame 10 */
    for (int i = 0; i < 10; ++i) chick_player_tick(&pl, 40);
    assert(pl.current_frame == 10);

    for (int k = 1; k <= 2; ++k) { /* taps 2 and 3 */
        uint32_t tk = t + (uint32_t)k * 250u;
        chick_touch_update(&tc, true, 205, 300, tk, &hb);
        ev = chick_touch_update(&tc, false, 205, 300, tk + 60, &hb);
        assert(ev.type == CHICK_GESTURE_TAP_CHICK);
        chick_fsm_on_gesture(&fsm, &ev, tk + 60);
        assert(fsm.state == CHICK_STATE_TAP_REACT);
        assert(chick_fsm_take_anim_cmd(&fsm, &cmd));
        assert(cmd.speed_only);
        assert(fabsf(cmd.speed - 1.15f) < 0.001f);
        apply_cmd_to_player(&pl, &cmd);
        assert(pl.clip_id == react_clip);
        assert(pl.current_frame == 10); /* not reset to frame 0 */
        assert(fabsf(pl.speed - 1.15f) < 0.001f);
    }
    printf("[PASS] 9a Tap during TAP_REACT keeps clip/frame and bumps speed to 1.15x\n");

    /* 9b. 4th tap within 1.5s -> MULTI_TAP_ANGRY hard-cuts to angry */
    {
        uint32_t tk = t + 3u * 250u;
        chick_touch_update(&tc, true, 205, 300, tk, &hb);
        ev = chick_touch_update(&tc, false, 205, 300, tk + 60, &hb);
        assert(ev.type == CHICK_GESTURE_MULTI_TAP_ANGRY);
        chick_fsm_on_gesture(&fsm, &ev, tk + 60);
        assert(fsm.state == CHICK_STATE_ANGRY);
        assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && !cmd.speed_only && cmd.clip_id == CHICK_CLIP_ANGRY);
        apply_cmd_to_player(&pl, &cmd);
        assert(pl.clip_id == CHICK_CLIP_ANGRY && pl.current_frame == 0);
        assert(fabsf(pl.speed - 1.0f) < 0.001f);
    }
    printf("[PASS] 9b 4th tap within 1.5s hard-cuts to ANGRY\n");

    /* 9c. Single tap in IDLE / AUTO_WALK / CALL_WALK still triggers immediately */
    chick_fsm_tick(&fsm, 40, t + 5000, true); /* angry finishes -> idle */
    assert(fsm.state == CHICK_STATE_IDLE);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    t = 20000;
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 300 }, t);
    assert(fsm.state == CHICK_STATE_TAP_REACT);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && !cmd.speed_only && fabsf(cmd.speed - 1.0f) < 0.001f);
    chick_fsm_tick(&fsm, 40, t + 40, true);
    assert(fsm.state == CHICK_STATE_IDLE);
    chick_fsm_take_anim_cmd(&fsm, &cmd);

    /* AUTO_WALK */
    chick_fsm_init(&fsm, 0, 14, 12345);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_tick(&fsm, 36000, 36000, false);
    assert(fsm.state == CHICK_STATE_AUTO_WALK);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 300 }, 36100);
    assert(fsm.state == CHICK_STATE_TAP_REACT);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && !cmd.speed_only);
    assert(cmd.clip_id == CHICK_CLIP_HAPPY || cmd.clip_id == CHICK_CLIP_SHY || cmd.clip_id == CHICK_CLIP_PROUD);

    /* CALL_WALK */
    chick_fsm_init(&fsm, 0, 12, 5);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_EMPTY, 280, 80 }, 1000);
    assert(fsm.state == CHICK_STATE_CALL_WALK);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_tick(&fsm, 50, 1050, false);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 300 }, 1100);
    assert(fsm.state == CHICK_STATE_TAP_REACT);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && !cmd.speed_only);
    assert(cmd.clip_id == CHICK_CLIP_HAPPY || cmd.clip_id == CHICK_CLIP_SHY || cmd.clip_id == CHICK_CLIP_PROUD);
    printf("[PASS] 9c Single tap in IDLE / AUTO_WALK / CALL_WALK triggers TAP_REACT immediately\n");

    /* 10. Night surprise wake -> IDLE (idle_life) held 2500 ms before SIT_DOWN */
    chick_fsm_init(&fsm, 0, 23, 99);
    assert(fsm.state == CHICK_STATE_SIT_LOOP);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 300 }, 500);
    assert(fsm.state == CHICK_STATE_SURPRISE_WAKE);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    uint32_t t_end = 3060; /* surprise finished */
    chick_fsm_tick(&fsm, 40, t_end, true);
    assert(fsm.state == CHICK_STATE_IDLE);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_IDLE_LIFE && cmd.loop);
    chick_fsm_tick(&fsm, 40, t_end + 40, false); /* next frame: must NOT sit down */
    assert(fsm.state == CHICK_STATE_IDLE);
    chick_fsm_tick(&fsm, 960, t_end + 1000, false);
    assert(fsm.state == CHICK_STATE_IDLE);
    chick_fsm_tick(&fsm, 1400, t_end + 2400, false);
    assert(fsm.state == CHICK_STATE_IDLE);
    assert(!chick_fsm_take_anim_cmd(&fsm, &cmd)); /* still idle_life, no new clip */
    chick_fsm_tick(&fsm, 100, t_end + 2500, false);
    assert(fsm.state == CHICK_STATE_SIT_DOWN);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_SIT_SLEEP && cmd.seg_idx == CHICK_SIT_SEG_DOWN);
    printf("[PASS] 10a Night surprise wake holds IDLE/idle_life at +40/+1000/+2400 ms, SIT_DOWN at +2500 ms\n");

    /* 10b. Tap during the buffer interrupts it */
    chick_fsm_init(&fsm, 0, 1, 77); /* 01:00 night */
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 300 }, 500);
    assert(fsm.state == CHICK_STATE_SURPRISE_WAKE);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    t_end = 3060;
    chick_fsm_tick(&fsm, 40, t_end, true);
    assert(fsm.state == CHICK_STATE_IDLE);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_tick(&fsm, 1200, t_end + 1200, false);
    assert(fsm.state == CHICK_STATE_IDLE);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 300 }, t_end + 1200);
    assert(fsm.state == CHICK_STATE_TAP_REACT);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && !cmd.speed_only);
    assert(cmd.clip_id == CHICK_CLIP_HAPPY || cmd.clip_id == CHICK_CLIP_SHY || cmd.clip_id == CHICK_CLIP_PROUD);
    assert(!fsm.night_wake_buffer);
    printf("[PASS] 10b Tap during night wake buffer interrupts it (TAP_REACT)\n");

    free(idx_buf); free(rgb_buf); free(rgb_buf1); free(rle_buf); free(blob);
}


static void test_vec_additions(void)
{
    chick_touch_t tc;
    chick_touch_init(&tc);
    chick_rect_t hb = { .x1 = 129, .y1 = 260, .x2 = 281, .y2 = 454 };
    /* Empty tap inside top clock/date zone (y<=201) is not a call */
    chick_touch_update(&tc, true, 60, 150, 1000, &hb);
    chick_gesture_event_t ev = chick_touch_update(&tc, false, 60, 150, 1100, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);
    /* Same x below the zone is a call */
    chick_touch_update(&tc, true, 60, 300, 2000, &hb);
    ev = chick_touch_update(&tc, false, 60, 300, 2100, &hb);
    assert(ev.type == CHICK_GESTURE_TAP_EMPTY);
    /* Settings open: touches ignored, and the release after closing is swallowed */
    chick_touch_set_blocked(&tc, true);
    chick_touch_update(&tc, true, 205, 330, 3000, &hb);
    ev = chick_touch_update(&tc, false, 205, 330, 3100, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);
    chick_touch_set_blocked(&tc, false);
    ev = chick_touch_update(&tc, false, 205, 330, 3200, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);
    chick_touch_update(&tc, true, 205, 330, 4000, &hb);
    ev = chick_touch_update(&tc, false, 205, 330, 4100, &hb);
    assert(ev.type == CHICK_GESTURE_TAP_CHICK);
    printf("[PASS] Clock-zone empty-tap exclusion + settings-open touch blocking verified\n");

    /* PET_SLEEP / PET_WAKE mapping */
    chick_fsm_t fsm;
    chick_anim_cmd_t cmd;
    chick_fsm_init(&fsm, 0, 12, 7);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_force_sleep(&fsm, 100);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && chick_fsm_is_sleeping(&fsm));
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_SIT_SLEEP && cmd.seg_idx == CHICK_SIT_SEG_DOWN);
    chick_fsm_tick(&fsm, 40, 2000, true);
    assert(fsm.state == CHICK_STATE_SIT_LOOP);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    chick_fsm_tick(&fsm, 40, 20000, false);
    assert(fsm.state == CHICK_STATE_SIT_LOOP); /* forced sleep holds */
    chick_fsm_force_wake(&fsm, 21000);
    assert(fsm.state == CHICK_STATE_SURPRISE_WAKE);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_SURPRISE);
    chick_fsm_tick(&fsm, 40, 24000, true);
    assert(fsm.state == CHICK_STATE_IDLE);
    printf("[PASS] PET_SLEEP -> sit_sleep (held) and PET_WAKE -> surprise_wake verified\n");

    /* Scaled hit box */
    chick_rect_t r = chick_fsm_get_hit_box(&fsm);
    assert(r.x2 - r.x1 == 2 * CHICK_HIT_HALF_W);
    printf("[PASS] Hit box scaled for 0.69x chick (%d x %d)\n", r.x2 - r.x1, r.y2 - r.y1);
}

static bool is_nonjump_positive(chick_clip_id_t c)
{
    return c == CHICK_CLIP_PROUD || c == CHICK_CLIP_SHY;
}

/* Bring a night FSM from sit-sleep to the post-wake IDLE grace window. */
static uint32_t night_to_idle(chick_fsm_t *fsm, chick_anim_cmd_t *cmd, uint8_t hour, uint32_t seed)
{
    chick_fsm_init(fsm, 0, hour, seed);
    assert(fsm->state == CHICK_STATE_SIT_LOOP);
    chick_fsm_take_anim_cmd(fsm, cmd);
    chick_fsm_on_gesture(fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 330 }, 100);
    assert(fsm->state == CHICK_STATE_SURPRISE_WAKE);
    assert(chick_fsm_take_anim_cmd(fsm, cmd) && cmd->clip_id == CHICK_CLIP_SURPRISE);
    chick_fsm_tick(fsm, 40, 3000, true);
    assert(fsm->state == CHICK_STATE_IDLE && fsm->night_wake_buffer);
    chick_fsm_take_anim_cmd(fsm, cmd);
    return 3000;
}

static void test_night_no_happy(void)
{
    chick_fsm_t fsm;
    chick_anim_cmd_t cmd;
    const uint8_t hours[3] = { 23, 2, 6 };
    unsigned night_proud = 0, night_shy = 0, day_happy = 0;

    for (unsigned h = 0; h < 3; ++h) {
        for (uint32_t seed = 1; seed <= 40; ++seed) {
            /* 1. Repeated TAP_CHICK at night */
            uint32_t t = night_to_idle(&fsm, &cmd, hours[h], seed * 7919u);
            for (int k = 0; k < 12; ++k) {
                t += 200;
                chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 330 }, t);
                if (fsm.state == CHICK_STATE_TAP_REACT && chick_fsm_take_anim_cmd(&fsm, &cmd) && !cmd.speed_only) {
                    assert(cmd.clip_id != CHICK_CLIP_HAPPY);
                    assert(is_nonjump_positive(cmd.clip_id));
                    if (cmd.clip_id == CHICK_CLIP_PROUD) night_proud++; else night_shy++;
                } else {
                    (void)chick_fsm_take_anim_cmd(&fsm, &cmd);
                }
                t += 100;
                chick_fsm_tick(&fsm, 40, t, true); /* reaction finished -> idle */
                (void)chick_fsm_take_anim_cmd(&fsm, &cmd);
                if (fsm.state != CHICK_STATE_IDLE) {
                    /* night idle falls back to sit-sleep after the grace window; wake again */
                    t = night_to_idle(&fsm, &cmd, hours[h], seed * 31u + (uint32_t)k);
                }
                fsm.night_wake_buffer = true; fsm.night_wake_buffer_ms = t; /* stay in grace window */
            }

            /* 2. CALL_WALK arrival celebration at night */
            t = night_to_idle(&fsm, &cmd, hours[h], seed * 104729u);
            chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_EMPTY, 270, 330 }, t + 50);
            if (fsm.state == CHICK_STATE_CALL_WALK) {
                (void)chick_fsm_take_anim_cmd(&fsm, &cmd);
                for (int step = 0; step < 200 && fsm.state == CHICK_STATE_CALL_WALK; ++step) {
                    t += 50;
                    chick_fsm_tick(&fsm, 50, t, false);
                }
                assert(fsm.state == CHICK_STATE_CALL_ARRIVE);
                assert(chick_fsm_take_anim_cmd(&fsm, &cmd));
                assert(cmd.clip_id != CHICK_CLIP_HAPPY && is_nonjump_positive(cmd.clip_id));
            }

            /* 3. Empty tap where the chick already stands -> celebrate at night */
            t = night_to_idle(&fsm, &cmd, hours[h], seed * 15485863u);
            chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_EMPTY, (int16_t)fsm.pet_x, 330 }, t + 50);
            assert(fsm.state == CHICK_STATE_CALL_ARRIVE);
            assert(chick_fsm_take_anim_cmd(&fsm, &cmd));
            assert(cmd.clip_id != CHICK_CLIP_HAPPY && is_nonjump_positive(cmd.clip_id));

            /* 4. Long-press soothe after angry at night */
            t = night_to_idle(&fsm, &cmd, hours[h], seed * 32452843u);
            chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_MULTI_TAP_ANGRY, 205, 330 }, t + 50);
            assert(fsm.state == CHICK_STATE_ANGRY);
            (void)chick_fsm_take_anim_cmd(&fsm, &cmd);
            chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_LONG_PRESS_START, 205, 330 }, t + 100);
            assert(fsm.state == CHICK_STATE_SOOTHE_REACT);
            assert(chick_fsm_take_anim_cmd(&fsm, &cmd));
            assert(cmd.clip_id != CHICK_CLIP_HAPPY && is_nonjump_positive(cmd.clip_id));
        }
    }
    assert(night_proud > 0 && night_shy > 0);
    printf("[PASS] Night (23/02/06h): TAP_CHICK x12, CALL_WALK arrival, in-place call, angry soothe never emit HAPPY (proud=%u shy=%u)\n",
           night_proud, night_shy);

    /* Daytime TAP_CHICK still includes HAPPY */
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        chick_fsm_init(&fsm, 0, 12, seed * 7919u);
        (void)chick_fsm_take_anim_cmd(&fsm, &cmd);
        uint32_t t = 0;
        for (int k = 0; k < 12; ++k) {
            t += 200;
            if (fsm.state != CHICK_STATE_IDLE) { fsm.state = CHICK_STATE_IDLE; fsm.prio = CHICK_PRIO_IDLE; }
            chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 205, 330 }, t);
            if (chick_fsm_take_anim_cmd(&fsm, &cmd) && !cmd.speed_only && cmd.clip_id == CHICK_CLIP_HAPPY) day_happy++;
            t += 100;
            chick_fsm_tick(&fsm, 40, t, true);
            (void)chick_fsm_take_anim_cmd(&fsm, &cmd);
        }
    }
    assert(day_happy > 0);
    printf("[PASS] Daytime (12h): TAP_CHICK still emits HAPPY (%u times)\n", day_happy);
}


/* Walk ticks until the FSM leaves `st` (bounded). */
static uint32_t run_until_left(chick_fsm_t *fsm, chick_state_t st, uint32_t t, bool fin_each)
{
    for (int i = 0; i < 400 && fsm->state == st; ++i) {
        t += 50;
        chick_fsm_tick(fsm, 50, t, fin_each);
    }
    return t;
}

/* Night: wake from sit-sleep, then call the chick to empty-tap x (clamped by the FSM). */
static uint32_t night_wake_and_call(chick_fsm_t *fsm, chick_anim_cmd_t *cmd, int16_t x)
{
    chick_fsm_init(fsm, 0, 23, 4242);
    chick_fsm_take_anim_cmd(fsm, cmd);
    chick_fsm_on_gesture(fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 245, 330 }, 100);
    assert(fsm->state == CHICK_STATE_SURPRISE_WAKE);
    chick_fsm_tick(fsm, 40, 3000, true);
    assert(fsm->state == CHICK_STATE_IDLE);
    chick_fsm_take_anim_cmd(fsm, cmd);
    chick_fsm_on_gesture(fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_EMPTY, x, 330 }, 3100);
    uint32_t t = 3100;
    if (fsm->state == CHICK_STATE_CALL_WALK) t = run_until_left(fsm, CHICK_STATE_CALL_WALK, t, false);
    assert(fsm->state == CHICK_STATE_CALL_ARRIVE);
    t += 40;
    chick_fsm_tick(fsm, 40, t, true); /* celebration done -> idle */
    assert(fsm->state == CHICK_STATE_IDLE);
    return t;
}

static void test_night_nest_center(void)
{
    chick_fsm_t fsm;
    chick_anim_cmd_t cmd;

    /* Boot / wrist wake directly at night -> straw centre x=245 */
    chick_fsm_init(&fsm, 0, 23, 1);
    assert(fsm.pet_x == 245.0f && fsm.state == CHICK_STATE_SIT_LOOP);
    chick_fsm_init(&fsm, 0, 3, 1);
    assert(fsm.pet_x == 245.0f);
    chick_fsm_init(&fsm, 0, 12, 1);
    assert(fsm.pet_x == 205.0f); /* daytime unchanged */
    fsm.pet_x = 270.0f;
    chick_fsm_on_wake(&fsm, 1000, 2, 0);
    assert(fsm.pet_x == 245.0f && fsm.state == CHICK_STATE_SIT_LOOP);
    printf("[PASS] Night boot / night wrist-wake places chick at x=245; daytime boot stays x=205\n");

    /* Night safe zone [195, 295] for empty-tap calls */
    assert(CHICK_NIGHT_SAFE_X_MIN == 195 && CHICK_NIGHT_SAFE_X_MAX == 295 && CHICK_NIGHT_X == 245);
    uint32_t t = night_wake_and_call(&fsm, &cmd, 20);
    assert(fsm.pet_x == 195.0f);
    t = night_wake_and_call(&fsm, &cmd, 400);
    assert(fsm.pet_x == 295.0f);
    /* Daytime far edge */
    chick_fsm_init(&fsm, 0, 12, 5);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_EMPTY, 20, 330 }, 100);
    assert(fsm.target_x == CHICK_FAR_MARGIN);
    chick_fsm_init(&fsm, 0, 12, 5);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_EMPTY, 400, 330 }, 100);
    assert(fsm.target_x == CHICK_SCREEN_W - CHICK_FAR_MARGIN);
    printf("[PASS] Night empty-tap calls clamp to [195, 295]; daytime expands with depth\n");

    /* Entering night mode while awake at daytime x=205 -> walk to 245, then SIT_DOWN */
    chick_fsm_init(&fsm, 0, 22, 9);
    assert(fsm.pet_x == 205.0f && fsm.state == CHICK_STATE_IDLE);
    fsm.hour_of_day = 23;
    chick_fsm_tick(&fsm, 40, 100, false);
    assert(fsm.state == CHICK_STATE_NEST_WALK);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_WALK_RIGHT);
    t = run_until_left(&fsm, CHICK_STATE_NEST_WALK, 100, false);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 245.0f);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_SIT_SLEEP);

    /* Entering night mode from daytime x=130 (outside coop zone) -> clamped to 195, walks to 245 */
    chick_fsm_init(&fsm, 0, 22, 9);
    fsm.pet_x = 130.0f;
    fsm.hour_of_day = 0;
    chick_fsm_tick(&fsm, 40, 100, false);
    assert(fsm.state == CHICK_STATE_NEST_WALK && fsm.pet_x == 195.0f);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_WALK_RIGHT);
    for (int i = 0; i < 400 && fsm.state == CHICK_STATE_NEST_WALK; ++i) {
        assert(fsm.pet_x >= 195.0f && fsm.pet_x <= 295.0f);
        chick_fsm_tick(&fsm, 50, 200 + (uint32_t)i * 50u, false);
    }
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 245.0f);

    /* Entering night while already asleep (daytime PET_SLEEP) at x=205 -> walk to 245 */
    chick_fsm_init(&fsm, 0, 22, 9);
    chick_fsm_force_sleep(&fsm, 10);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 205.0f);
    fsm.hour_of_day = 23;
    chick_fsm_tick(&fsm, 40, 100, false);
    assert(fsm.state == CHICK_STATE_NEST_WALK);
    run_until_left(&fsm, CHICK_STATE_NEST_WALK, 100, false);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 245.0f);
    printf("[PASS] Entering night mode: walks to x=245 before SIT_DOWN (awake, clamped from 130, asleep)\n");

    /* After surprise wake + 2.5 s buffer, away from centre -> walk to 245 then SIT_DOWN */
    t = night_wake_and_call(&fsm, &cmd, 20);
    assert(fsm.pet_x == 195.0f);
    /* idle after the celebration: night idle returns to sleep -> nest walk */
    t += 40;
    chick_fsm_tick(&fsm, 40, t, false);
    assert(fsm.state == CHICK_STATE_NEST_WALK);
    t = run_until_left(&fsm, CHICK_STATE_NEST_WALK, t, false);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 245.0f);

    /* Same, but the return happens through the 2.5 s grace buffer without moving:
     * wake at centre, buffer expires, |x-245| = 0 -> direct SIT_DOWN */
    chick_fsm_init(&fsm, 0, 1, 77);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 245, 330 }, 100);
    chick_fsm_tick(&fsm, 40, 3000, true);
    assert(fsm.state == CHICK_STATE_IDLE && fsm.night_wake_buffer);
    chick_fsm_tick(&fsm, 40, 3000 + 2500, false);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 245.0f);

    /* Grace buffer expires while off-centre (|x-245| > 6): walk first.
     * Move the chick during the buffer by calling it, then let the call finish. */
    chick_fsm_init(&fsm, 0, 1, 77);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){ CHICK_GESTURE_TAP_CHICK, 245, 330 }, 100);
    chick_fsm_tick(&fsm, 40, 3000, true);
    assert(fsm.night_wake_buffer);
    fsm.pet_x = 290.0f; /* as if a call had moved it, buffer still pending */
    chick_fsm_tick(&fsm, 40, 3000 + 2500, false);
    assert(fsm.state == CHICK_STATE_NEST_WALK);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.clip_id == CHICK_CLIP_WALK_LEFT);
    run_until_left(&fsm, CHICK_STATE_NEST_WALK, 5500, false);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 245.0f);
    printf("[PASS] Night return to sleep after surprise wake: walks to x=245 when off-centre, direct SIT_DOWN at centre\n");

    /* PET_SLEEP at night, off-centre -> walk to 245 then SIT_DOWN */
    t = night_wake_and_call(&fsm, &cmd, 400);
    assert(fsm.pet_x == 295.0f);
    chick_fsm_force_sleep(&fsm, t + 10);
    assert(fsm.state == CHICK_STATE_NEST_WALK);
    run_until_left(&fsm, CHICK_STATE_NEST_WALK, t + 10, false);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 245.0f && fsm.sit_night_mode);

    /* PET_SLEEP at night within tolerance -> direct SIT_DOWN, position kept */
    const float near_x[4] = { 239.0f, 251.0f, 240.0f, 250.0f };
    for (int i = 0; i < 4; ++i) {
        t = night_wake_and_call(&fsm, &cmd, 400);
        fsm.pet_x = near_x[i];
        chick_fsm_force_sleep(&fsm, t + 10);
        assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == near_x[i]);
    }
    /* Just outside tolerance -> walk */
    t = night_wake_and_call(&fsm, &cmd, 400);
    fsm.pet_x = 251.5f;
    chick_fsm_force_sleep(&fsm, t + 10);
    assert(fsm.state == CHICK_STATE_NEST_WALK);
    t = night_wake_and_call(&fsm, &cmd, 400);
    fsm.pet_x = 238.5f;
    chick_fsm_force_sleep(&fsm, t + 10);
    assert(fsm.state == CHICK_STATE_NEST_WALK);

    /* PET_SLEEP in daytime keeps daytime behaviour: sits where it stands */
    chick_fsm_init(&fsm, 0, 12, 3);
    chick_fsm_force_sleep(&fsm, 10);
    assert(fsm.state == CHICK_STATE_SIT_DOWN && fsm.pet_x == 205.0f);
    printf("[PASS] Night PET_SLEEP: walks to x=245 when |x-245|>6, direct SIT_DOWN when |x-245|<=6; daytime PET_SLEEP unchanged\n");
}

static void test_sunrise_and_rounded_touch(void)
{
    chick_fsm_t fsm; chick_anim_cmd_t cmd;
    chick_fsm_init(&fsm, 0, 6, 123);
    chick_fsm_take_anim_cmd(&fsm, &cmd);
    fsm.hour_of_day = 7;
    chick_fsm_tick(&fsm, 33, 33, false);
    assert(fsm.state == CHICK_STATE_SIT_UP);
    assert(chick_fsm_take_anim_cmd(&fsm, &cmd) && cmd.seg_idx == CHICK_SIT_SEG_UP);
    chick_fsm_init(&fsm, 0, 6, 123);
    chick_fsm_force_sleep(&fsm, 1);
    fsm.hour_of_day = 7;
    chick_fsm_tick(&fsm, 33, 34, false);
    assert(fsm.state == CHICK_STATE_SIT_LOOP);
    chick_touch_t touch; chick_touch_init(&touch);
    chick_rect_t hit = { 130, 250, 280, 454 };
    chick_touch_update(&touch, true, 20, 480, 100, &hit);
    assert(chick_touch_update(&touch, false, 20, 480, 200, &hit).type == CHICK_GESTURE_NONE);
    chick_touch_update(&touch, true, 60, 420, 300, &hit);
    assert(chick_touch_update(&touch, false, 60, 420, 400, &hit).type == CHICK_GESTURE_TAP_EMPTY);
    puts("[PASS] Sunrise auto wake, explicit hold and rounded corner touch guard");
}

static void test_day_idle_rest(void)
{
    chick_fsm_t fsm; chick_anim_cmd_t cmd;
    chick_fsm_init(&fsm, 0, 8, 123);
    assert(chick_fsm_take_anim_cmd(&fsm,&cmd) && cmd.clip_id==CHICK_CLIP_IDLE_LIFE);
    assert(!cmd.loop && fabsf(cmd.speed-CHICK_IDLE_SPEED)<0.001f);
    fsm.next_auto_ms=60000;
    chick_fsm_tick(&fsm, 6000, 6000, true);
    uint32_t rest=fsm.idle_rest_duration_ms;
    assert(rest>=CHICK_IDLE_REST_MIN_MS && rest<=CHICK_IDLE_REST_MAX_MS);
    assert(!chick_fsm_take_anim_cmd(&fsm,&cmd));
    chick_fsm_tick(&fsm, rest-1, 6000+rest-1, true);
    assert(!chick_fsm_take_anim_cmd(&fsm,&cmd));
    chick_fsm_tick(&fsm, 1, 6000+rest, true);
    assert(chick_fsm_take_anim_cmd(&fsm,&cmd) && cmd.clip_id==CHICK_CLIP_IDLE_LIFE && !cmd.loop);
    assert(fsm.idle_rest_duration_ms==0);
    chick_fsm_tick(&fsm, 6000, 12000+rest, true);
    assert(fsm.idle_rest_duration_ms);
    chick_fsm_on_gesture(&fsm, &(chick_gesture_event_t){CHICK_GESTURE_TAP_CHICK,205,300}, 12001+rest);
    assert(fsm.state==CHICK_STATE_TAP_REACT && chick_fsm_take_anim_cmd(&fsm,&cmd));
    assert(fabsf(cmd.speed-1.0f)<0.001f);
    puts("[PASS] Day idle slows to 0.8x, holds 6-9s, rest is interruptible");
}

static void test_meadow(void)
{
    chick_fsm_t f;
    chick_fsm_init(&f, 0, 12, 17);
    for (int i = 0; i < 4; i++) {
        int y = i % 2 ? 446 : 340;
        int x = i < 2 ? 12 : 398;
        chick_fsm_on_gesture(&f, &(chick_gesture_event_t){CHICK_GESTURE_TAP_EMPTY,x,y}, 0);
        for (int j = 0; j < 250 && f.state == CHICK_STATE_CALL_WALK; j++) {
            chick_fsm_tick(&f, 20, j * 20, false);
            chick_rect_t box = chick_fsm_get_hit_box(&f);
            assert(box.y1 > 190 && box.x1 >= 8 && box.x2 <= 402);
            for (int k = 0; k < 4; k++) {
                int dx = abs((k & 1 ? box.x1 : box.x2) - 205) - 94;
                int dy = abs((k & 2 ? box.y1 : box.y2) - 251) - 140;
                if (dx > 0 && dy > 0) assert(dx*dx + dy*dy <= 103*103);
            }
        }
        assert(f.state == CHICK_STATE_CALL_ARRIVE && f.ground_y == y);
        assert(f.pet_x == (i < 2 ? chick_meadow_margin(y) : 410 - chick_meadow_margin(y)));
        chick_fsm_tick(&f, 20, 5100, true);
    }
    chick_fsm_on_gesture(&f, &(chick_gesture_event_t){CHICK_GESTURE_TAP_EMPTY,130,340}, 5200);
    chick_fsm_tick(&f, 200, 5400, false);
    assert(f.ground_y < 446);
    f.hour_of_day = 23;
    chick_fsm_tick(&f, 20, 5420, false);
    assert(f.ground_y == 412 && f.target_y == 412);
    puts("[PASS] Meadow depth, arrival, rounded hit bounds and night transition");
}

static void test_peck(void)
{
    chick_fsm_t f;
    int seen[2]={0};
    for (unsigned seed=1; seed<=100; ++seed) {
        chick_fsm_init(&f,0,12,seed);
        assert(f.next_auto_ms>=1800 && f.next_auto_ms<=3800);
        chick_fsm_tick(&f,20,f.next_auto_ms,false);
        assert(f.state==CHICK_STATE_AUTO_WALK);
        bool left=f.target_x < f.pet_x;
        chick_fsm_tick(&f,10000,46000,false);
        if (f.state==CHICK_STATE_ACTIVITY && f.activity==CHICK_SCRATCH)
            chick_fsm_tick(&f,40,46100,true);
        if (f.state!=CHICK_STATE_PECK) continue;
        assert(f.forage && f.grain_y==f.ground_y);
        assert(fabsf(f.grain_x-f.pet_x-(left?-72:72)*chick_meadow_scale(f.ground_y))<=.51f);
        ++seen[left];
        assert(f.pending_cmd.clip_id==(left ? CHICK_CLIP_PECK_LEFT : CHICK_CLIP_PECK_RIGHT));
        assert(!f.pending_cmd.loop);
        float x=f.pet_x, y=f.pet_y;
        chick_fsm_tick(&f,200,46200,false);
        assert(f.pet_x==x && f.pet_y==y);
        chick_fsm_t copy=f;
        chick_fsm_on_gesture(&copy,&(chick_gesture_event_t){CHICK_GESTURE_TAP_CHICK,0,0},46201);
        assert(copy.state==CHICK_STATE_TAP_REACT);
        copy=f;
        copy.hour_of_day=23;
        chick_fsm_tick(&copy,40,46240,false);
        assert(copy.state==CHICK_STATE_NEST_WALK || copy.state==CHICK_STATE_SIT_DOWN);
        chick_fsm_tick(&f,40,48000,true);
        assert(f.state==CHICK_STATE_PECK && f.look_ms>=550 && f.look_ms<=1300);
        chick_fsm_tick(&f,40,49400,true);
        assert(f.state==CHICK_STATE_IDLE || f.state==CHICK_STATE_AUTO_WALK);
        assert(!f.forage);
        if (f.state==CHICK_STATE_IDLE) {
            assert(f.pending_cmd.seg_idx==CHICK_SEG_PROFILE_REST);
            assert(f.pending_cmd.clip_id==(left?CHICK_CLIP_PECK_LEFT:CHICK_CLIP_PECK_RIGHT));
        }
        chick_fsm_tick(&f,40,84000,false);
        chick_fsm_tick(&f,10000,94000,false);
        assert(f.state!=CHICK_STATE_PECK);
    }
    assert(seen[0] && seen[1]);
    chick_fsm_init(&f,0,23,1);
    assert(!chick_fsm_peck(&f,0));
    printf("[PASS] Peck after walk: %d right, %d left, interruption, night, cooldown verified\n",seen[0],seen[1]);
}

static void test_home_window(void)
{
    unsigned found=0, moved_on=0;
    for (unsigned seed=1;seed<=100;seed++) {
        chick_fsm_t f;
        chick_fsm_init(&f,0,12,seed);
        bool grain=f.forage, walked=false, ate=false;
        for (unsigned t=33;t<15000;t+=33) {
            bool done=f.state==CHICK_STATE_PECK && (f.look_ms || t-f.state_enter_ms>=1920);
            if (f.state==CHICK_STATE_ACTIVITY && f.activity==CHICK_SCRATCH)
                done=t-f.state_enter_ms>=1320;
            chick_fsm_tick(&f,33,t,done);
            if (f.state==CHICK_STATE_AUTO_WALK) {
                walked=true;
                if (ate) { moved_on++; break; }
            }
            if (f.state==CHICK_STATE_PECK) ate=true;
            if (walked && f.state!=CHICK_STATE_AUTO_WALK && f.state!=CHICK_STATE_PECK &&
                !(f.state==CHICK_STATE_ACTIVITY && f.activity==CHICK_SCRATCH)) break;
        }
        assert(walked && grain==ate);
        found+=ate;
    }
    assert(found>0 && found<100 && moved_on>0 && moved_on<found);
    printf("[PASS] 15s home: 100 departures, %u forage, %u short follow-ups\n",found,moved_on);
}

static void test_daily_life(void)
{
    unsigned seen[6]={0}, walk=0, meals[2]={0}, naps[2]={0};
    for(int period=0;period<2;period++) for(unsigned seed=1;seed<=400;seed++) {
        chick_fsm_t f;
        chick_fsm_init(&f,0,period?12:8,seed);
        meals[period]+=f.forage;
        chick_fsm_resume_day(&f,4000,4000);
        assert(f.state==CHICK_STATE_IDLE);
        chick_fsm_resume_day(&f,60000,60000);
        if (f.state==CHICK_STATE_AUTO_WALK) {
            ++walk;
            chick_fsm_tick(&f,10000,70000,false);
        }
        if (f.state!=CHICK_STATE_ACTIVITY) continue;
        ++seen[f.activity];
        naps[period]+=f.activity==CHICK_NOD;
        assert(f.pending_cmd.seg_idx==f.activity && !f.pending_cmd.loop);
        chick_fsm_t copy=f;
        chick_fsm_on_gesture(&copy,&(chick_gesture_event_t){CHICK_GESTURE_TAP_CHICK,205,330},70001);
        assert(copy.state==(f.activity==CHICK_NOD ? CHICK_STATE_SURPRISE_WAKE : CHICK_STATE_TAP_REACT));
        copy=f;
        copy.hour_of_day=23;
        chick_fsm_tick(&copy,33,70033,false);
        assert(copy.state==CHICK_STATE_NEST_WALK || copy.state==CHICK_STATE_SIT_DOWN);
        chick_fsm_tick(&f,33,73000,true);
        if (f.activity==CHICK_SCRATCH) assert(f.state==CHICK_STATE_PECK);
    }
    for(int k=1;k<=5;k++) assert(seen[k]>0);
    assert(walk && meals[0]>meals[1] && naps[0]<naps[1]);
    puts("[PASS] Daily routines, time preferences, resume, scratch-peck, tap and night");
}

static void test_weather(void)
{
    unsigned seen=0;
    for(int d=1;d<=30;d++) for(int m=0;m<1440;m++) {
        chick_weather_t w=chick_forecast(d,m);
        seen|=1u<<w;
        if(w==SKY_RAIN) assert(chick_forecast(d,m+26)==SKY_AFTER);
        chick_light_t light=chick_light(m);
        assert(light.warmth>=0 && light.warmth<=255 && light.dark>=0 && light.dark<=255);
    }
    assert(seen==15 && chick_light(720).dark==0 && chick_light(1260).dark==255);
    for(unsigned seed=1;seed<=100;seed++) {
        chick_fsm_t f;
        chick_fsm_init(&f,0,10,seed);
        chick_fsm_tick(&f,33,4000,false);
        chick_fsm_weather(&f,SKY_RAIN,4100);
        chick_fsm_tick(&f,33,4100,false);
        assert(f.weather_walk && f.target_x==SHELTER_X && f.target_y==SHELTER_Y);
        chick_fsm_tick(&f,5000,9100,false);
        assert(f.pet_x==SHELTER_X && f.pet_y==SHELTER_Y && !f.forage);
        assert(f.pending_cmd.seg_idx==CHICK_SEG_SHELTER && f.facing_left);
        f.shelter_opacity=255;
        float under=chick_pose_scale(&f);
        assert(SHELTER_Y-200*under>=278 && SHELTER_X-80*under>208 && SHELTER_X+80*under<320);
        assert(chick_fsm_get_hit_box(&f).x1==(int16_t)(SHELTER_X-CHICK_HIT_HALF_W*under));
        f.shelter_opacity=128;
        assert(chick_pose_scale(&f)>under && chick_pose_scale(&f)<chick_meadow_scale(SHELTER_Y));
        f.shelter_opacity=0;
        chick_fsm_tick(&f,33,20000,true);
        assert(f.state==CHICK_STATE_IDLE);
        assert(f.pending_cmd.seg_idx==CHICK_SEG_SHELTER_BLINK && !f.pending_cmd.loop);
        chick_fsm_t copy=f;
        chick_fsm_on_gesture(&copy,&(chick_gesture_event_t){CHICK_GESTURE_TAP_CHICK,279,330},20100);
        assert(copy.state==CHICK_STATE_TAP_REACT);
        chick_fsm_weather(&f,SKY_AFTER,21000);
        assert(!f.forage && f.pending_cmd.clip_id==CHICK_CLIP_PECK_LEFT &&
               f.pending_cmd.seg_idx==CHICK_SEG_PROFILE_REST);
        chick_fsm_tick(&f,33,22000,false);
        assert(f.weather_walk && f.target_x==POOL_X && f.target_y==POOL_Y);
        chick_fsm_tick(&f,5000,27000,false);
        assert(f.visited_pool && f.activity==CHICK_FLUTTER && f.pet_y==POOL_Y);
        chick_fsm_weather(&f,SKY_CLEAR,27500);
        assert(!f.visited_pool);
        f.hour_of_day=23;
        chick_fsm_tick(&f,33,28000,false);
        assert(f.state==CHICK_STATE_NEST_WALK || f.state==CHICK_STATE_SIT_DOWN);
    }
    puts("[PASS] Forecast, daylight, shelter, tap, puddle, clearing and night");
}

static void catch_hold_bug(chick_catch_t *c, float x, float y)
{
    c->bug_x = x;
    c->bug_y = y;
    c->orbit_rx = 0.0f;
    c->orbit_ry = 0.0f;
    c->hesitate_ms = 2000u;
    c->bug_vx = 0.0f;
    c->bug_vy = 0.0f;
}

static int16_t catch_tap_x_toward(float pet_x, bool facing_left)
{
    return (int16_t)(facing_left ? (pet_x - 40.0f) : (pet_x + 40.0f));
}

static bool catch_predict_apex_hit(const chick_catch_t *src, float pet_x, int16_t ground_y, float scale)
{
    chick_catch_t sim = *src;
    for (int i = 0; i < 7; ++i) {
        chick_catch_advance_orbit(&sim, 0.025f, pet_x);
    }
    bool face_left = sim.bug_x < pet_x;
    return chick_catch_hit_distance(&sim, pet_x, ground_y, scale, face_left) <= 1.0f;
}

static chick_catch_event_t catch_tick_until_event(chick_catch_t *c, uint32_t *t, float pet_x,
                                                 int16_t ground_y, bool night, int max_steps)
{
    chick_catch_event_t done = CHICK_CATCH_EV_NONE;
    for (int step = 0; step < max_steps; ++step) {
        *t += 10;
        chick_catch_event_t r = chick_catch_tick(c, 10, *t, pet_x, ground_y, 1.0f, night, night, true, true);
        if (r != CHICK_CATCH_EV_NONE) { done = r; break; }
    }
    return done;
}

static void test_catch_minigame(void)
{
    chick_catch_t c;
    chick_fsm_t f;
    chick_fsm_init(&f, 1000, 10, 42);
    chick_catch_init(&c, 1000, 12345);
    assert(c.phase == CHICK_CATCH_IDLE && !chick_catch_is_visible(&c));
    assert(c.next_spawn_ms >= 1000 + CHICK_CATCH_IDLE_MIN_MS &&
           c.next_spawn_ms <= 1000 + CHICK_CATCH_IDLE_MAX_MS);

    /* Top clock area double-tap must never spawn. */
    assert(!chick_catch_check_double_tap(&c, 200, 120, 2000, f.pet_x, f.ground_y, 1.0f, false, true));
    assert(!chick_catch_check_double_tap(&c, 200, 120, 2200, f.pet_x, f.ground_y, 1.0f, false, true));
    assert(c.phase == CHICK_CATCH_IDLE);

    /* Double-tap on empty meadow spawns butterfly immediately. */
    assert(!chick_catch_check_double_tap(&c, 220, 360, 3000, f.pet_x, f.ground_y, 1.0f, false, true));
    assert(chick_catch_check_double_tap(&c, 224, 364, 3250, f.pet_x, f.ground_y, 1.0f, false, true));
    assert(c.phase == CHICK_CATCH_FLYING && !c.firefly && c.engaged && c.bug_visible);
    assert(c.bug_kind == BUG_NORMAL);

    /* Fly and catch 5 times in a row -> full combo celebration -> clean IDLE. */
    uint32_t t = 3250;
    for (uint8_t k = 1; k <= CHICK_CATCH_MAX_COMBO; ++k) {
        bool predicted = false;
        bool face_left = false;
        for (int step = 0; step < 800; ++step) {
            t += 10;
            chick_catch_tick(&c, 10, t, f.pet_x, f.ground_y, 1.0f, false, false, true, true);
            assert(c.bug_x >= CHICK_CATCH_X_MIN && c.bug_x <= CHICK_CATCH_X_MAX);
            assert(c.bug_y >= CHICK_CATCH_Y_MIN && c.bug_y <= CHICK_CATCH_Y_MAX);
            if (c.bug_kind == BUG_BEE) {
                /* Restraint path is covered separately; skip bees in the combo chain. */
                c.force_next_normal = true;
                chick_catch_setup_bug(&c, f.pet_x, f.ground_y, 1.0f, false);
                continue;
            }
            if (c.phase == CHICK_CATCH_FLYING && catch_predict_apex_hit(&c, f.pet_x, f.ground_y, 1.0f)) {
                predicted = true;
                face_left = c.bug_x < f.pet_x;
                break;
            }
        }
        assert(predicted);
        chick_catch_event_t ev = CHICK_CATCH_EV_NONE;
        assert(chick_catch_on_tap(&c, catch_tap_x_toward(f.pet_x, face_left), 350, f.pet_x, f.ground_y, 1.0f, &ev));
        assert(ev == CHICK_CATCH_EV_POUNCE && c.phase == CHICK_CATCH_POUNCE);
        chick_fsm_catch_react(&f, t, CHICK_CATCH_ACT_POUNCE, c.facing_left);
        assert(f.state == CHICK_STATE_ACTIVITY && f.activity == CHICK_FLUTTER);

        bool saw_jump = false;
        bool saw_hitstop = false;
        chick_catch_event_t done_ev = CHICK_CATCH_EV_NONE;
        for (int step = 0; step < 80; ++step) {
            t += 10;
            chick_catch_event_t r = chick_catch_tick(&c, 10, t, f.pet_x, f.ground_y, 1.0f, false, false, true, true);
            if (c.jump_offset_y > 10.0f) saw_jump = true;
            if (c.hitstop_ms > 0) saw_hitstop = true;
            if (r != CHICK_CATCH_EV_NONE) { done_ev = r; break; }
        }
        assert(saw_jump && saw_hitstop && c.combo == k && c.particle_count >= 8u);
        if (k < CHICK_CATCH_MAX_COMBO) {
            assert(done_ev == CHICK_CATCH_EV_HIT && c.phase == CHICK_CATCH_HIT);
            chick_fsm_catch_react(&f, t, CHICK_CATCH_ACT_HIT, c.facing_left);
            assert(f.pending_cmd.clip_id == CHICK_CLIP_HAPPY);
            for (int step = 0; step < 120 && c.phase != CHICK_CATCH_FLYING; ++step) {
                t += 10;
                chick_catch_tick(&c, 10, t, f.pet_x, f.ground_y, 1.0f, false, false, true, true);
            }
            assert(c.phase == CHICK_CATCH_FLYING);
        } else {
            assert(done_ev == CHICK_CATCH_EV_CELEBRATE && c.phase == CHICK_CATCH_CELEBRATE);
            chick_catch_event_t end_ev = CHICK_CATCH_EV_NONE;
            for (int step = 0; step < 200 && c.phase != CHICK_CATCH_IDLE; ++step) {
                t += 10;
                end_ev = chick_catch_tick(&c, 10, t, f.pet_x, f.ground_y, 1.0f, false, false, true, true);
            }
            assert(end_ev == CHICK_CATCH_EV_END && c.phase == CHICK_CATCH_IDLE && c.combo == 0);
        }
    }

    /* Two misses end the round cleanly; night mode uses firefly and non-jumping PROUD reaction. */
    chick_fsm_init(&f, t, 23, 99);
    assert(chick_catch_spawn(&c, f.pet_x, f.ground_y, 1.0f, true, true));
    assert(c.firefly);
    for (int m = 1; m <= 2; ++m) {
        catch_hold_bug(&c, CHICK_CATCH_X_MIN, CHICK_CATCH_Y_MIN);
        chick_catch_event_t ev = CHICK_CATCH_EV_NONE;
        assert(chick_catch_on_tap(&c, 200, 340, f.pet_x, f.ground_y, 1.0f, &ev));
        assert(ev == CHICK_CATCH_EV_POUNCE);
        chick_catch_event_t miss_ev = CHICK_CATCH_EV_NONE;
        for (int step = 0; step < 80; ++step) {
            t += 10;
            chick_catch_event_t r = chick_catch_tick(&c, 10, t, f.pet_x, f.ground_y, 1.0f, true, true, true, true);
            assert(c.jump_offset_y <= 12.1f);
            if (r != CHICK_CATCH_EV_NONE) { miss_ev = r; break; }
        }
        assert(miss_ev == CHICK_CATCH_EV_MISS && c.misses == (uint8_t)m);
        chick_fsm_catch_react(&f, t, CHICK_CATCH_ACT_HIT, false);
        assert(f.pending_cmd.clip_id == CHICK_CLIP_PROUD);
        for (int step = 0; step < 120; ++step) {
            t += 10;
            chick_catch_event_t r = chick_catch_tick(&c, 10, t, f.pet_x, f.ground_y, 1.0f, true, true, true, true);
            if (m == 2 && r == CHICK_CATCH_EV_END) break;
            if (m == 1 && c.phase == CHICK_CATCH_FLYING) break;
        }
    }
    assert(c.phase == CHICK_CATCH_IDLE);

    /* Rain immediately cancels active butterfly; idle timeout exits cleanly. */
    assert(chick_catch_spawn(&c, 205, 446, 1.0f, false, false));
    assert(chick_catch_tick(&c, 33, t + 33, 205, 446, 1.0f, false, false, false, true) == CHICK_CATCH_EV_END);
    assert(c.phase == CHICK_CATCH_IDLE);

    assert(chick_catch_spawn(&c, 205, 446, 1.0f, false, false));
    assert(chick_catch_tick(&c, CHICK_CATCH_FLY_TIMEOUT + 50, t + CHICK_CATCH_FLY_TIMEOUT + 100,
                            205, 446, 1.0f, false, false, true, true) == CHICK_CATCH_EV_END);
    assert(c.phase == CHICK_CATCH_IDLE);

    puts("[PASS] Butterfly/firefly catch mini-game: spawn, lead-time 5-combo, 2-miss, night, rain & timeout");
}

static void test_catch_arcade_skill(void)
{
    chick_catch_t c;
    chick_fsm_t f;
    chick_fsm_init(&f, 1000, 10, 42);
    uint32_t t = 4000;
    float pet_x = f.pet_x;
    int16_t gy = f.ground_y;
    float lunge_r = chick_catch_lunge_x(pet_x, false, 1.0f);
    float target_y = chick_catch_target_y(gy, 1.0f);

    /* 1. Lead-time apex: bug keeps moving during 0..175ms; wrong-direction tap misses. */
    assert(chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true));
    float start_x = c.bug_x, start_y = c.bug_y;
    chick_catch_event_t ev = CHICK_CATCH_EV_NONE;
    bool face_left = c.bug_x < pet_x;
    assert(chick_catch_on_tap(&c, catch_tap_x_toward(pet_x, face_left), 350, pet_x, gy, 1.0f, &ev));
    for (int i = 0; i < 10; ++i) {
        t += 10;
        chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
    }
    assert(c.phase == CHICK_CATCH_POUNCE && !c.apex_resolved);
    assert(fabsf(c.bug_x - start_x) > 0.4f || fabsf(c.bug_y - start_y) > 0.4f);

    assert(chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true));
    /* Place the bug far enough right that only a rightward pounce can reach it. */
    catch_hold_bug(&c, pet_x + 50.0f, target_y);
    assert(chick_catch_hit_distance(&c, pet_x, gy, 1.0f, false) <= 1.0f);
    assert(chick_catch_hit_distance(&c, pet_x, gy, 1.0f, true) > 1.0f);
    assert(chick_catch_on_tap(&c, (int16_t)(pet_x - 40.0f), 350, pet_x, gy, 1.0f, &ev));
    assert(c.facing_left);
    chick_catch_event_t miss_ev = catch_tick_until_event(&c, &t, pet_x, gy, false, 80);
    assert(c.apex_resolved && !c.pounce_will_hit);
    assert(miss_ev == CHICK_CATCH_EV_MISS && c.misses == 1);

    /* Center tap defaults to the bug's side. */
    assert(chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true));
    c.bug_x = pet_x + 50.0f;
    assert(chick_catch_on_tap(&c, (int16_t)pet_x, 350, pet_x, gy, 1.0f, &ev));
    assert(!c.facing_left);

    /* 2. Perfect vs Good grading and shrinking hitboxes with combo. */
    float rx0, ry0, rx3, ry3;
    chick_catch_hit_radii(0, 1.0f, &rx0, &ry0);
    chick_catch_hit_radii(3, 1.0f, &rx3, &ry3);
    assert(rx0 > rx3 && ry0 > ry3);
    assert(rx3 >= 32.0f && ry3 >= 22.0f);

    assert(chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true));
    catch_hold_bug(&c, lunge_r, target_y);
    assert(chick_catch_on_tap(&c, catch_tap_x_toward(pet_x, false), 350, pet_x, gy, 1.0f, &ev));
    for (int i = 0; i < 20 && !c.apex_resolved; ++i) {
        t += 10;
        chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
    }
    assert(c.apex_resolved && c.last_grade == CHICK_CATCH_GRADE_PERFECT && c.pounce_will_hit);

    assert(chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true));
    catch_hold_bug(&c, lunge_r + rx0 * 0.70f, target_y);
    float d_good = chick_catch_hit_distance(&c, pet_x, gy, 1.0f, false);
    assert(d_good > CHICK_CATCH_PERFECT_D && d_good <= 1.0f);
    assert(chick_catch_on_tap(&c, catch_tap_x_toward(pet_x, false), 350, pet_x, gy, 1.0f, &ev));
    for (int i = 0; i < 20 && !c.apex_resolved; ++i) {
        t += 10;
        chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
    }
    assert(c.apex_resolved && c.last_grade == CHICK_CATCH_GRADE_GOOD);

    /* Combo shrink: a point that was Good at combo 0 falls outside at combo 3. */
    chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true);
    c.combo = 3;
    catch_hold_bug(&c, lunge_r + rx0 * 0.92f, target_y);
    assert(chick_catch_hit_distance(&c, pet_x, gy, 1.0f, false) > 1.0f);

    /* 3. BUG_BEE restraint vs sting. */
    chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true);
    assert(c.bug_kind == BUG_NORMAL); /* combo 0 never rolls bee/golden */
    c.combo = 2;
    c.bug_kind = BUG_BEE;
    c.last_was_bee = true;
    uint8_t combo_before = c.combo;
    t += 10;
    chick_catch_tick(&c, CHICK_CATCH_BEE_MS + 20, t + CHICK_CATCH_BEE_MS + 20, pet_x, gy, 1.0f, false, false, true, true);
    assert(c.phase == CHICK_CATCH_FLYING && c.combo == combo_before);
    assert(c.bug_kind == BUG_NORMAL);

    int bees = 0, golds = 0, normals = 0, bee_streak = 0, max_bee_streak = 0;
    for (uint32_t seed = 1; seed <= 400; ++seed) {
        chick_catch_init(&c, 1000, seed);
        chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true);
        assert(c.bug_kind == BUG_NORMAL);
        c.combo = 1;
        c.last_was_bee = false;
        chick_catch_setup_bug(&c, pet_x, gy, 1.0f, false);
        if (c.bug_kind == BUG_BEE) { bees++; bee_streak = 1; }
        else { bee_streak = 0; if (c.bug_kind == BUG_GOLDEN) golds++; else normals++; }
        chick_catch_bug_kind_t prev = c.bug_kind;
        c.combo = 2;
        chick_catch_setup_bug(&c, pet_x, gy, 1.0f, false);
        if (c.bug_kind == BUG_BEE) {
            bees++;
            bee_streak = (prev == BUG_BEE) ? 2 : 1;
            if (bee_streak > max_bee_streak) max_bee_streak = bee_streak;
        }
    }
    assert(bees > 20 && golds > 10 && normals > 20);
    assert(max_bee_streak <= 1);

    chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true);
    c.combo = 2;
    c.bug_kind = BUG_BEE;
    catch_hold_bug(&c, lunge_r, target_y);
    assert(chick_catch_on_tap(&c, catch_tap_x_toward(pet_x, false), 350, pet_x, gy, 1.0f, &ev));
    chick_catch_event_t stung = CHICK_CATCH_EV_NONE;
    for (int i = 0; i < 30; ++i) {
        t += 10;
        chick_catch_event_t r = chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
        if (r == CHICK_CATCH_EV_STUNG) { stung = r; break; }
    }
    assert(stung == CHICK_CATCH_EV_STUNG && c.combo == 0 && c.misses == 1);
    chick_fsm_catch_react(&f, t, CHICK_CATCH_ACT_STUNG, c.facing_left);
    assert(f.pending_cmd.clip_id == CHICK_CLIP_SURPRISE);

    /* 4. Golden butterfly: 1.38x speed, +2 score, doubled particle burst. */
    chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true);
    float base_spd = chick_catch_orbit_speed(&c);
    c.bug_kind = BUG_GOLDEN;
    float gold_spd = chick_catch_orbit_speed(&c);
    assert(fabsf(gold_spd / base_spd - 1.38f) < 0.001f);
    c.combo = 0;
    catch_hold_bug(&c, lunge_r, target_y);
    uint16_t score_before = c.score;
    assert(chick_catch_on_tap(&c, catch_tap_x_toward(pet_x, false), 350, pet_x, gy, 1.0f, &ev));
    bool saw_stop = false;
    for (int i = 0; i < 40; ++i) {
        t += 10;
        chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
        if (c.hitstop_ms > 0) {
            saw_stop = true;
            assert(c.particle_count == 0);
        }
        if (saw_stop && c.hitstop_ms == 0 && c.particle_count > 0) break;
    }
    assert(c.score == score_before + 2u);
    assert(c.particle_count == 24u); /* Perfect 12 doubled for golden */

    /* 5. combo >= 2 feint dash and pause-reverse. */
    chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true);
    c.combo = 2;
    chick_catch_setup_bug(&c, pet_x, gy, 1.0f, false);
    bool saw_dash = false, saw_reverse = false;
    float dir_before = c.orbit_dir;
    for (int i = 0; i < 800 && !(saw_dash && saw_reverse); ++i) {
        t += 10;
        chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
        if (c.feint_kind == 1u) {
            float dashed = chick_catch_orbit_speed(&c);
            c.feint_kind = 0;
            float undash = chick_catch_orbit_speed(&c);
            c.feint_kind = 1u;
            assert(fabsf(dashed / undash - 1.75f) < 0.001f);
            saw_dash = true;
        }
        if (c.feint_kind == 2u && c.hesitate_ms == 0 && c.orbit_dir == -dir_before) {
            saw_reverse = true;
        }
        if (c.feint_kind == 0) dir_before = c.orbit_dir;
    }
    assert(saw_dash && saw_reverse);

    /* 6. 70ms hit-stop freeze, then 12 vs 8 particle burst. */
    chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true);
    catch_hold_bug(&c, lunge_r, target_y);
    assert(chick_catch_on_tap(&c, catch_tap_x_toward(pet_x, false), 350, pet_x, gy, 1.0f, &ev));
    for (int i = 0; i < 20 && c.hitstop_ms == 0; ++i) {
        t += 10;
        chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
    }
    assert(c.hitstop_ms > 0 && c.hitstop_ms <= CHICK_CATCH_HITSTOP_MS);
    float freeze_x = c.bug_x, freeze_y = c.bug_y, freeze_jump = c.jump_offset_y, freeze_dx = c.pounce_dx;
    uint16_t stop_left = c.hitstop_ms;
    t += 10;
    chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
    assert(c.bug_x == freeze_x && c.bug_y == freeze_y);
    assert(c.jump_offset_y == freeze_jump && c.pounce_dx == freeze_dx);
    assert(c.particle_count == 0);
    assert(c.hitstop_ms < stop_left);
    for (int i = 0; i < 12 && c.particle_count == 0; ++i) {
        t += 10;
        chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
    }
    assert(c.particle_count == 12u); /* Perfect burst */

    chick_catch_spawn(&c, pet_x, gy, 1.0f, false, true);
    float rx, ry;
    chick_catch_hit_radii(0, 1.0f, &rx, &ry);
    catch_hold_bug(&c, lunge_r + rx * 0.70f, target_y);
    assert(chick_catch_on_tap(&c, catch_tap_x_toward(pet_x, false), 350, pet_x, gy, 1.0f, &ev));
    for (int i = 0; i < 40 && c.particle_count == 0; ++i) {
        t += 10;
        chick_catch_tick(&c, 10, t, pet_x, gy, 1.0f, false, false, true, true);
    }
    assert(c.last_grade == CHICK_CATCH_GRADE_GOOD && c.particle_count == 8u);

    puts("[PASS] Catch arcade skill: lead-time, direction, Perfect/Good, bee, golden, feint, hit-stop");
}

static void test_day_coop_feed(void)
{
    chick_feed_t fd;
    uint32_t t = 10000;
    chick_feed_init(&fd, t, 77);
    assert(fd.scene == CHICK_WORLD_COOP_DAY && fd.food_level == 0 && !fd.hungry);

    /* Tapping outside bowl does nothing. */
    chick_feed_event_t ev = CHICK_FEED_EV_NONE;
    assert(!chick_feed_on_tap(&fd, 40, 40, t, &ev));
    assert(fd.food_level == 0);

    /* 3 taps on the bowl fill it 0 -> 1 -> 2 -> 3 with falling grain particles; 4th tap caps at 3. */
    assert(chick_feed_on_tap(&fd, CHICK_FEED_BOWL_X, CHICK_FEED_BOWL_Y, t, &ev));
    assert(fd.food_level == 1 && fd.grain_count == 6 && ev == CHICK_FEED_EV_HAPPY_NO_EAT);
    t += 200;
    assert(chick_feed_on_tap(&fd, CHICK_FEED_BOWL_X + 10, CHICK_FEED_BOWL_Y - 5, t, &ev));
    assert(fd.food_level == 2);
    t += 200;
    assert(chick_feed_on_tap(&fd, CHICK_FEED_BOWL_X - 8, CHICK_FEED_BOWL_Y + 6, t, &ev));
    assert(fd.food_level == 3);
    t += 200;
    assert(chick_feed_on_tap(&fd, CHICK_FEED_BOWL_X, CHICK_FEED_BOWL_Y, t, &ev));
    assert(fd.food_level == 3);

    /* Finish happy_full back to idle. */
    t += 1300;
    chick_feed_tick(&fd, 1300, t, true);
    assert(fd.phase == CHICK_FEED_IDLE && fd.grain_count == 0);

    /* Full bowl feeds 3 separate meals: 3 -> 2 -> 1 -> 0. */
    for (int meal = 1; meal <= 3; ++meal) {
        chick_feed_trigger_hungry(&fd, t);
        ev = chick_feed_tick(&fd, 33, t + 33, false);
        assert(ev == CHICK_FEED_EV_START_EAT && fd.phase == CHICK_FEED_WALK_TO_BOWL);
        /* Walk to bowl */
        for (int s = 0; s < 40 && fd.phase == CHICK_FEED_WALK_TO_BOWL; ++s) {
            t += 33;
            chick_feed_tick(&fd, 33, t, false);
        }
        assert(fd.phase == CHICK_FEED_EATING);
        /* Finish peck animation -> consumes 1/3 */
        t += 100;
        ev = chick_feed_tick(&fd, 100, t, true);
        assert(ev == CHICK_FEED_EV_ATE_ONE && !fd.hungry && fd.food_level == (uint8_t)(3 - meal));
        t += 1300;
        chick_feed_tick(&fd, 1300, t, true);
        assert(fd.phase == CHICK_FEED_IDLE);
    }
    assert(fd.food_level == 0);

    /* Empty bowl + hungry: checks empty bowl, then walks out right -> switches to meadow forage. */
    chick_feed_trigger_hungry(&fd, t);
    ev = chick_feed_tick(&fd, 33, t + 33, false);
    assert(ev == CHICK_FEED_EV_EMPTY_LOOK && fd.phase == CHICK_FEED_CHECK_EMPTY);
    t += 1200;
    chick_feed_tick(&fd, 1200, t, true);
    assert(fd.phase == CHICK_FEED_LEAVE_FOR_MEADOW);
    chick_feed_event_t sw_ev = CHICK_FEED_EV_NONE;
    for (int s = 0; s < 120; ++s) {
        t += 33;
        chick_feed_event_t r = chick_feed_tick(&fd, 33, t, false);
        if (r != CHICK_FEED_EV_NONE) { sw_ev = r; break; }
    }
    assert(sw_ev == CHICK_FEED_EV_SWITCH_TO_MEADOW_FORAGE && fd.scene == CHICK_WORLD_MEADOW);

    /* Mid-check rescue: if user taps bowl while chick is checking empty bowl, chick eats instead of leaving! */
    chick_feed_enter_coop_day(&fd, t);
    chick_feed_trigger_hungry(&fd, t);
    assert(chick_feed_tick(&fd, 33, t + 33, false) == CHICK_FEED_EV_EMPTY_LOOK);
    assert(chick_feed_on_tap(&fd, CHICK_FEED_BOWL_X, CHICK_FEED_BOWL_Y, t + 100, &ev));
    assert(fd.food_level == 1 && fd.phase == CHICK_FEED_WALK_TO_BOWL);

    /* Three-meal windows (07:00-08:00 / 12:00-13:00 / 18:00-19:00):
     * trigger once per meal slot, never pull back within the same meal, re-arm outside window. */
    assert(chick_feed_meal_slot(419) == 0 && chick_feed_meal_slot(420) == 1 && chick_feed_meal_slot(479) == 1 && chick_feed_meal_slot(480) == 0);
    assert(chick_feed_meal_slot(719) == 0 && chick_feed_meal_slot(720) == 2 && chick_feed_meal_slot(779) == 2 && chick_feed_meal_slot(780) == 0);
    assert(chick_feed_meal_slot(1079) == 0 && chick_feed_meal_slot(1080) == 3 && chick_feed_meal_slot(1139) == 3 && chick_feed_meal_slot(1140) == 0);
    assert(chick_feed_meal_slot(1380) == 0);

    fd.last_meal_slot = 0;
    assert(!chick_feed_should_auto_enter(&fd, 415));
    assert(chick_feed_should_auto_enter(&fd, 420));   /* 07:00 breakfast triggers once */
    assert(!chick_feed_should_auto_enter(&fd, 435));  /* still breakfast: do NOT re-enter */
    assert(!chick_feed_should_auto_enter(&fd, 500));  /* 08:20 resets slot */
    assert(chick_feed_should_auto_enter(&fd, 725));   /* 12:05 lunch triggers once */
    assert(!chick_feed_should_auto_enter(&fd, 750));  /* still lunch: do NOT re-enter */
    assert(!chick_feed_should_auto_enter(&fd, 900));  /* 15:00 resets slot */
    assert(chick_feed_should_auto_enter(&fd, 1085));  /* 18:05 dinner triggers once */
    assert(!chick_feed_should_auto_enter(&fd, 1130)); /* still dinner: do NOT re-enter */

    puts("[PASS] Day coop food bowl: 3-tap fill, 3-meal drain, empty-bowl meadow forage, rescue & 3-meal windows");
}

static void test_redteam_regressions(void)
{
    /* 1. Night firefly pounce & hit must NOT be immediately aborted to SIT_DOWN
     *    on the next FSM tick, and night_wake_buffer must NOT underflow uint32_t. */
    chick_fsm_t f;
    uint32_t t = 10000;
    chick_fsm_init(&f, t, 23, 42);
    chick_fsm_force_wake(&f, t);
    t += 500;
    chick_fsm_tick(&f, 33, t, true); /* finish SURPRISE_WAKE -> IDLE with buffer */
    assert(f.state == CHICK_STATE_IDLE && f.night_wake_buffer);

    /* User pounces on firefly at night */
    t += 200;
    chick_fsm_catch_react(&f, t, CHICK_CATCH_ACT_POUNCE, false);
    assert(f.state == CHICK_STATE_ACTIVITY);
    /* Next tick during pounce must NOT abort to SIT_DOWN / NEST_WALK */
    t += 33;
    chick_fsm_tick(&f, 33, t, false);
    assert(f.state == CHICK_STATE_ACTIVITY);

    /* Hit reaction (PROUD) completes -> enters IDLE with active night_wake_buffer
     * so chick stays awake for the next firefly instead of slamming into sleep. */
    t += 430;
    chick_fsm_catch_react(&f, t, CHICK_CATCH_ACT_HIT, false);
    assert(f.state == CHICK_STATE_TAP_REACT);
    t += 500;
    chick_fsm_tick(&f, 33, t, true);
    assert(f.state == CHICK_STATE_IDLE && f.night_wake_buffer);
    /* 100ms later (well within 2.5s grace), chick MUST still be IDLE (no uint32 underflow!) */
    t += 100;
    chick_fsm_tick(&f, 100, t, false);
    assert(f.state == CHICK_STATE_IDLE);
    /* After full 2.5s untouched, chick naturally goes back to sleep */
    t += CHICK_NIGHT_WAKE_BUFFER_MS;
    chick_fsm_tick(&f, CHICK_NIGHT_WAKE_BUFFER_MS, t, false);
    assert(f.state == CHICK_STATE_SIT_DOWN);

    /* 2. Swipe across screen must NOT fire TAP_CHICK or TAP_EMPTY on release,
     *    and dragging far away then back must NOT fire LONG_PRESS. */
    chick_touch_t tc;
    chick_touch_init(&tc);
    chick_rect_t hb = { 130, 260, 280, 454 };
    chick_touch_update(&tc, true, 200, 350, 100, &hb);
    chick_touch_update(&tc, true, 310, 350, 180, &hb); /* 110px horizontal swipe */
    chick_gesture_event_t ev = chick_touch_update(&tc, false, 310, 350, 240, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);

    /* Swipe on empty meadow must not fire TAP_EMPTY */
    chick_touch_update(&tc, true, 80, 350, 500, &hb);
    chick_touch_update(&tc, true, 80, 430, 580, &hb); /* 80px vertical swipe */
    ev = chick_touch_update(&tc, false, 80, 430, 620, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);

    /* Drag far away then back before 800ms must not trigger long press */
    chick_touch_update(&tc, true, 200, 350, 1000, &hb);
    chick_touch_update(&tc, true, 290, 350, 1200, &hb);
    ev = chick_touch_update(&tc, true, 200, 350, 1900, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);
    ev = chick_touch_update(&tc, false, 200, 350, 1950, &hb);
    assert(ev.type == CHICK_GESTURE_NONE);

    /* 3. Peck hit-box near bottom screen edge must not produce NaN/UB */
    chick_fsm_init(&f, 0, 12, 9);
    f.state = CHICK_STATE_PECK;
    f.ground_y = 495;
    chick_rect_t pr = chick_fsm_get_hit_box(&f);
    assert(pr.x1 >= 0 && pr.x2 <= 410 && pr.x1 < pr.x2);

    /* 4. uint32_t wraparound safety in chick_catch_tick & chick_feed_tick */
    chick_catch_t c;
    uint32_t near_wrap = 0xFFFFF000u;
    chick_catch_init(&c, near_wrap, 7);
    c.next_spawn_ms = near_wrap + 5000u; /* wraps past 0 to 0x388 */
    assert(chick_catch_tick(&c, 33, near_wrap + 100u, 205, 446, 1.0f, false, false, true, true) == CHICK_CATCH_EV_NONE);
    assert(c.phase == CHICK_CATCH_IDLE); /* must NOT prematurely spawn before wraparound! */

    puts("[PASS] Red-team regressions: night firefly pounce/grace, swipe-cancel, peck sqrtf guard & u32 wrap");
}

static void test_sfx_synthesizer(void)
{
    chick_sfx_synth_t syn;
    int16_t buf[512];

    /* 1. Every SFX id renders finite, non-zero, bounded, click-free head & tail PCM */
    for (int id = (int)CHICK_SFX_CHIRP; id < (int)CHICK_SFX_COUNT; ++id) {
        chick_sfx_start(&syn, (chick_sfx_id_t)id, (id == CHICK_SFX_CATCH_HIT) ? 2u : 0u, 12345u + (uint32_t)id);
        assert(chick_sfx_is_active(&syn));
        assert(chick_sfx_name((chick_sfx_id_t)id)[0] != '\0');

        size_t total = 0;
        int32_t max_abs = 0;
        int64_t sum = 0;
        int16_t first_s = 0, last_s = 0;
        for (;;) {
            size_t n = chick_sfx_render(&syn, buf, 256, 60);
            if (n == 0) break;
            if (total == 0) first_s = buf[0];
            for (size_t i = 0; i < n; ++i) {
                int32_t a = buf[i] < 0 ? -(int32_t)buf[i] : (int32_t)buf[i];
                if (a > max_abs) max_abs = a;
                sum += buf[i];
                last_s = buf[i];
            }
            total += n;
            assert(total < CHICK_SFX_SAMPLE_RATE * 2u); /* every SFX must be compact (< 2s) */
        }
        assert(!chick_sfx_is_active(&syn));
        assert(total >= CHICK_SFX_SAMPLE_RATE / 25u); /* >= 40 ms */
        assert(max_abs > 500 && max_abs < 30000);     /* audible & safe headroom at 60% */
        assert(abs((int)first_s) < 256);              /* click-free start */
        assert(abs((int)last_s) < 64);                /* click-free silent tail */
        assert(llabs(sum / (long long)total) < 120);  /* negligible DC offset */
    }

    /* 2. Chunked rendering (64 frames) is bit-exact with larger buffer rendering (512 frames) */
    int16_t big[4096], small[4096];
    chick_sfx_start(&syn, CHICK_SFX_TEST_TONE, 0, 99u);
    size_t n_big = 0;
    while (n_big < 4096) {
        size_t got = chick_sfx_render(&syn, big + n_big, 512 < (4096 - n_big) ? 512 : (4096 - n_big), 80);
        if (!got) break;
        n_big += got;
    }
    chick_sfx_start(&syn, CHICK_SFX_TEST_TONE, 0, 99u);
    size_t n_small = 0;
    while (n_small < 4096) {
        size_t got = chick_sfx_render(&syn, small + n_small, 64 < (4096 - n_small) ? 64 : (4096 - n_small), 80);
        if (!got) break;
        n_small += got;
    }
    assert(n_big > 0 && n_big == n_small);
    assert(memcmp(big, small, n_big * sizeof(int16_t)) == 0);

    /* 3. Natural chirp variation across seeds vs deterministic test tone */
    int16_t c1[512], c2[512];
    chick_sfx_start(&syn, CHICK_SFX_CHIRP, 0, 101u);
    size_t l1 = chick_sfx_render(&syn, c1, 512, 70);
    chick_sfx_start(&syn, CHICK_SFX_CHIRP, 0, 202u);
    size_t l2 = chick_sfx_render(&syn, c2, 512, 70);
    assert(l1 == 512 && l2 == 512);
    assert(memcmp(c1, c2, sizeof(c1)) != 0);

    /* 4. Volume 0 renders exact silence; volume 100 stays below hard clipping */
    chick_sfx_start(&syn, CHICK_SFX_ANGRY, 0, 7u);
    size_t n0 = chick_sfx_render(&syn, buf, 512, 0);
    assert(n0 == 512);
    for (size_t i = 0; i < n0; ++i) assert(buf[i] == 0);

    chick_sfx_start(&syn, CHICK_SFX_CATCH_CELEBRATE, 0, 7u);
    int32_t peak100 = 0;
    for (;;) {
        size_t n = chick_sfx_render(&syn, buf, 512, 100);
        if (!n) break;
        for (size_t i = 0; i < n; ++i) {
            int32_t a = buf[i] < 0 ? -(int32_t)buf[i] : (int32_t)buf[i];
            if (a > peak100) peak100 = a;
        }
    }
    assert(peak100 > 12000 && peak100 < 32700);

    /* 5. Stop immediately silences active synth; invalid ID stays inactive */
    chick_sfx_start(&syn, CHICK_SFX_CHIRP, 0, 1u);
    assert(chick_sfx_is_active(&syn));
    chick_sfx_stop(&syn);
    assert(!chick_sfx_is_active(&syn));
    assert(chick_sfx_render(&syn, buf, 64, 60) == 0);
    chick_sfx_start(&syn, CHICK_SFX_NONE, 0, 1u);
    assert(!chick_sfx_is_active(&syn));

    /* 6. Combo pitch rises from combo 1 -> 5; Perfect is brighter; Stung is a low buzz-thud. */
    int16_t hit1[1024], hit5[1024], perfect[1024], stung[1024];
    chick_sfx_start(&syn, CHICK_SFX_CATCH_HIT, 1, 11u);
    size_t n1 = chick_sfx_render(&syn, hit1, 1024, 80);
    chick_sfx_start(&syn, CHICK_SFX_CATCH_HIT, 5, 11u);
    size_t n5 = chick_sfx_render(&syn, hit5, 1024, 80);
    chick_sfx_start(&syn, CHICK_SFX_CATCH_PERFECT, 3, 11u);
    size_t np = chick_sfx_render(&syn, perfect, 1024, 80);
    chick_sfx_start(&syn, CHICK_SFX_CATCH_STUNG, 0, 11u);
    size_t ns = chick_sfx_render(&syn, stung, 1024, 80);
    assert(n1 > 400 && n5 > 400 && np > 400 && ns > 400);
    int z1 = 0, z5 = 0, zp = 0;
    int64_t e_hit = 0, e_perfect = 0;
    for (size_t i = 1; i < 800; ++i) {
        if ((hit1[i - 1] < 0) != (hit1[i] < 0)) z1++;
        if ((hit5[i - 1] < 0) != (hit5[i] < 0)) z5++;
        if ((perfect[i - 1] < 0) != (perfect[i] < 0)) zp++;
        e_hit += (int64_t)hit1[i] * hit1[i];
        e_perfect += (int64_t)perfect[i] * perfect[i];
    }
    assert(z5 > z1);
    assert(zp > z1);
    assert(e_perfect > e_hit);

    /* Stung is a low buzz-thud: more energy near 140 Hz than near 1.2 kHz. */
    double g_low = 0.0, g_high = 0.0;
    {
        double coeff_l = 2.0 * cos(2.0 * 3.141592653589793 * 140.0 / (double)CHICK_SFX_SAMPLE_RATE);
        double coeff_h = 2.0 * cos(2.0 * 3.141592653589793 * 1200.0 / (double)CHICK_SFX_SAMPLE_RATE);
        double sl0 = 0, sl1 = 0, sl2 = 0, sh0 = 0, sh1 = 0, sh2 = 0;
        for (size_t i = 0; i < 800; ++i) {
            sl0 = (double)stung[i] + coeff_l * sl1 - sl2; sl2 = sl1; sl1 = sl0;
            sh0 = (double)stung[i] + coeff_h * sh1 - sh2; sh2 = sh1; sh1 = sh0;
        }
        g_low = sl1 * sl1 + sl2 * sl2 - coeff_l * sl1 * sl2;
        g_high = sh1 * sh1 + sh2 * sh2 - coeff_h * sh1 * sh2;
    }
    assert(g_low > g_high * 1.4);

    puts("[PASS] Procedural chick SFX synth: all events, click-free, chunk-exact, combo pitch, perfect & stung");
}

static void test_store_and_seasons(void)
{
    /* Season mapping covers all 12 months + invalid fallback */
    assert(chick_season_from_month(3) == CHICK_SEASON_SPRING);
    assert(chick_season_from_month(5) == CHICK_SEASON_SPRING);
    assert(chick_season_from_month(6) == CHICK_SEASON_SUMMER);
    assert(chick_season_from_month(8) == CHICK_SEASON_SUMMER);
    assert(chick_season_from_month(9) == CHICK_SEASON_AUTUMN);
    assert(chick_season_from_month(11) == CHICK_SEASON_AUTUMN);
    assert(chick_season_from_month(12) == CHICK_SEASON_WINTER);
    assert(chick_season_from_month(1) == CHICK_SEASON_WINTER);
    assert(chick_season_from_month(2) == CHICK_SEASON_WINTER);
    assert(chick_season_from_month(0) == CHICK_SEASON_SUMMER);

    /* Store defaults, step-milestone rewards, cap at 3, day rollover */
    chick_store_t st;
    chick_store_init(&st);
    assert(chick_store_valid(&st) && st.food_level == 1u);

    uint8_t bonus = 99;
    /* First observation on a day sets baseline without retroactive flood */
    assert(chick_store_apply_steps(&st, 20261227u, 1642u, &bonus));
    assert(bonus == 0 && st.reward_steps_k == 1u && st.food_level == 1u);
    /* Same milestone -> no change */
    assert(!chick_store_apply_steps(&st, 20261227u, 1999u, &bonus));
    assert(bonus == 0);
    /* Crossing 2,000 steps awards +1 grain (1 -> 2) */
    assert(chick_store_apply_steps(&st, 20261227u, 2050u, &bonus));
    assert(bonus == 1u && st.food_level == 2u && st.reward_steps_k == 2u);
    /* Crossing +3,000 more steps caps bowl cleanly at 3 */
    assert(chick_store_apply_steps(&st, 20261227u, 5200u, &bonus));
    assert(bonus == 1u && st.food_level == 3u && st.reward_steps_k == 5u);
    /* Next day resets baseline cleanly */
    assert(chick_store_apply_steps(&st, 20261228u, 120u, &bonus));
    assert(bonus == 0 && st.reward_steps_k == 0u && st.food_level == 3u);

    /* Feed & catch record updates */
    assert(chick_store_set_food(&st, 2u, false) && st.food_level == 2u && st.total_feeds == 0u);
    assert(chick_store_set_food(&st, 3u, true) && st.food_level == 3u && st.total_feeds == 1u);
    assert(chick_store_record_catch(&st, 3u) && st.best_catch_combo == 3u && st.total_catches == 1u);
    assert(chick_store_record_catch(&st, 2u) && st.best_catch_combo == 3u && st.total_catches == 2u);
    assert(chick_store_record_catch(&st, 5u) && st.best_catch_combo == 5u && st.total_catches == 3u);

    puts("[PASS] Care store & seasons: month->season, 1000-step grain rewards, rollover, feed/catch records");
}

int main(void)
{
    test_pack_and_decoder();
    test_touch_and_fsm();
    test_feel_refinements();
    test_vec_additions();
    test_night_no_happy();
    test_night_nest_center();
    test_sunrise_and_rounded_touch();
    test_day_idle_rest();
    test_meadow();
    test_peck();
    test_home_window();
    test_daily_life();
    test_weather();
    test_catch_minigame();
    test_catch_arcade_skill();
    test_day_coop_feed();
    test_redteam_regressions();
    test_sfx_synthesizer();
    test_store_and_seasons();
    printf("ALL HOST TESTS PASSED!\n");
        return 0;
}
