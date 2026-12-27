#pragma once
#include "chick_fsm.h"
#include "chick_pack.h"

/* Signed pose index: left -8, front 0, right 8. Reuse the same keyframes
 * in both directions. Retarget in place when a new gesture interrupts. */
typedef struct {
    int pose;
    bool active;
    uint16_t recover, until, rise;
    chick_anim_cmd_t next;
} chick_turn_t;

static inline int chick_heading(chick_clip_id_t clip)
{
    if (clip == CHICK_CLIP_PECK_LEFT || clip == CHICK_CLIP_WALK_LEFT) return -8;
    if (clip == CHICK_CLIP_PECK_RIGHT || clip == CHICK_CLIP_WALK_RIGHT) return 8;
    return 0;
}

static inline bool chick_turn_queue(chick_turn_t *turn, const chick_player_t *pl, chick_anim_cmd_t cmd)
{
    turn->next = cmd;
    /* Match a bent pose to the rising portion of the same clip. No second
     * downward stroke when a tap arrives mid-peck. */
    if (!turn->active && (pl->clip_id == CHICK_CLIP_PECK_LEFT || pl->clip_id == CHICK_CLIP_PECK_RIGHT)) {
        int f = pl->current_frame;
        if (f>=350 && cmd.seg_idx!=CHICK_SEG_SHELTER_BLINK && cmd.seg_idx!=CHICK_SEG_SHELTER) {
            turn->rise = f>358 ? 358 : f;
        } else if (f >= 8 && f < 36) {
            static const uint8_t lift[] = {35,35,34,33,31,29,28,28,29,30,31,31,31,31,31,31,30,29,28,28};
            turn->recover = f < 28 ? lift[f-8] : f+2;
            turn->until = 38;
        } else if (f >= 121 && f < 166) {
            turn->recover = f >= 158 ? f+3 : (f < 128 ? 164 : 159);
            turn->until = 171;
        }
    }
    turn->active = turn->rise || turn->recover != 0 || turn->pose != chick_heading(cmd.clip_id);
    return turn->active;
}

/* The caller holds the existing animation CPU request. Keep the ground position
 * fixed until the first frame of the destination clip has actually started. */
static inline bool chick_turn_step(chick_turn_t *turn, chick_player_t *pl, bool hurry)
{
    if (turn->rise) {
        uint16_t frame=turn->rise;
        turn->rise=frame>352 ? frame-3 : 0;
        return chick_player_decode_frame(pl,frame);
    }
    if (turn->recover) {
        uint16_t frame = turn->recover;
        turn->recover += 3;
        if (turn->recover >= turn->until) turn->recover = 0;
        return chick_player_decode_frame(pl,frame);
    }
    int goal = chick_heading(turn->next.clip_id);
    int stride = hurry ? 2 : 1;
    int delta = goal - turn->pose;
    int next = turn->pose + (delta > stride ? stride : delta < -stride ? -stride : delta);
    int side = next ? next : turn->pose;
    chick_clip_id_t clip = side < 0 ? CHICK_CLIP_PECK_LEFT : CHICK_CLIP_PECK_RIGHT;
    const chick_segment_t *seg = chick_pack_get_segment(pl->pack,clip,CHICK_SEG_TURN);
    if (next != goal && seg && seg->frame_count == 9) {
        if (pl->clip_id != clip || pl->seg_start != seg->start_frame) {
            if (!chick_player_play_segment(pl,clip,CHICK_SEG_TURN,1,false)) return false;
        }
        turn->pose = next;
        return chick_player_decode_frame(pl,seg->start_frame+8-(next<0 ? -next : next));
    }
    turn->pose = goal;
    turn->active = false;
    chick_anim_cmd_t cmd = turn->next;
    return chick_player_play_segment(pl,cmd.clip_id,cmd.seg_idx,cmd.speed,cmd.loop);
}
