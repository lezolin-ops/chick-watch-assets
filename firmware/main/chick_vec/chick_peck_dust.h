#pragma once
#include "chick_pack.h"

/* Draw only on the just-decoded colour/alpha planes. The indexed delta buffer
 * stays pristine. One seed per performance keeps trajectories stable on skips. */
static inline void chick_peck_dust(chick_player_t *pl, uint32_t seed)
{
    if (pl->clip_id != CHICK_CLIP_PECK_RIGHT && pl->clip_id != CHICK_CLIP_PECK_LEFT) return;
    const bool second = pl->current_frame >= 26;
    const int age = (int)pl->current_frame - (second ? 26 : 14);
    if (age < 0 || age >= 7) return;

    /* Mix the two contacts separately. The lighter second tap often has no debris. */
    uint32_t r = seed ^ (second ? 0x73a2bd91u : 0x192da7b5u);
    r = (r ^ (r >> 16)) * 0x7feb352du;
    r = (r ^ (r >> 15)) * 0x846ca68bu;
    r ^= r >> 16;
    unsigned roll = r % 100u;
    if (roll >= (second ? 48u : 72u)) return;
    int count = roll < (second ? 9u : 24u) ? 2 : 1;
    const chick_clip_meta_t *clip = chick_pack_get_clip(pl->pack, pl->clip_id);
    const int w = clip->crop_w, h = clip->crop_h;
    uint8_t *rgb = pl->rgba_buf[pl->front], *alpha = rgb + 2*w*h;
    for (int i = 0; i < count; ++i, r >>= 12) {
        int duration = 5 + (r & 3u) % 3u;
        if (age >= duration) continue;
        int height = (second ? 3 : 4) + ((r >> 2) & 3u);
        int range = 8 + ((r >> 4) & 7u);
        int t = age + 1;
        int dx = 4 + range*t/duration;
        int dy = (4*height*t*(duration+1-t) + (duration+1)*(duration+1)/2) /
                 ((duration+1)*(duration+1));
        /* Bill tip in render_peck.c canvas coordinates. */
        int x = 196 + (i ? -dx : dx);
        if (pl->clip_id == CHICK_CLIP_PECK_LEFT) x = clip->src_w - 1 - x;
        x -= clip->crop_x;
        int y = 254 - dy - clip->crop_y;
        uint16_t tint = (r & 0x80u) ? 0x7386u : 0x9b86u;
        int opacity = (second ? 145 : 178) * (duration + 1 - age) / (duration + 1);
        int width = i || (r & 0x100u) ? 1 : 2;
        for (int k = 0; k < width; ++k) {
            int px = x + (pl->clip_id == CHICK_CLIP_PECK_LEFT ? -k : k);
            if (px < 0 || px >= w || y < 0 || y >= h) continue;
            int pos = y*w + px;
            if (alpha[pos] != 0) continue; /* never paint over the beak */
            rgb[2*pos] = (uint8_t)tint;
            rgb[2*pos+1] = (uint8_t)(tint >> 8);
            alpha[pos] = (uint8_t)opacity;
        }
    }
}
