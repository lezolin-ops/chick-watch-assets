#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "chick_assets_index.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint16_t version;
    uint16_t clip_count;
    uint32_t max_frame_px;
    uint32_t max_rle_buf;
    uint32_t total_size;
    uint32_t reserved;
} chick_pack_header_t;

typedef struct __attribute__((packed)) {
    uint16_t id;
    uint16_t flags;
    uint16_t src_w;
    uint16_t src_h;
    uint16_t crop_x;
    uint16_t crop_y;
    uint16_t crop_w;
    uint16_t crop_h;
    uint16_t frame_count;
    uint16_t frame_ms;
    uint16_t palette_count;
    uint16_t seg_count;
    uint32_t palette_offset;
    uint32_t frame_table_offset;
    uint32_t seg_table_offset;
    uint32_t data_bytes;
} chick_clip_meta_t;

typedef struct __attribute__((packed)) {
    uint16_t start_frame;
    uint16_t frame_count;
    uint8_t  loopable;
    uint8_t  pad0;
    uint16_t pad1;
} chick_segment_t;

typedef struct __attribute__((packed)) {
    uint32_t data_offset;
    uint32_t data_size;
    uint16_t raw_rle_size;
    uint16_t flags;
} chick_frame_entry_t;

typedef struct {
    const uint8_t *base;
    size_t         size;
    const chick_pack_header_t *hdr;
    const chick_clip_meta_t   *clips;
} chick_pack_t;

typedef struct {
    const chick_pack_t *pack;
    uint8_t  *idx_buf;      /* size >= max_frame_px */
    uint8_t  *rgba_buf[2];  /* RGB565A8 double buffers, each >= max_frame_px * 3 */
    uint8_t   front;        /* buffer currently handed to LVGL */
    const uint8_t *palette; /* palette of the clip being displayed (3 bytes/entry) */
    const uint8_t *pal_override; /* optional remapped 128-entry fur palette (NULL = native yellow) */
    uint8_t  *rle_buf;      /* size >= max_rle_buf */
    size_t    idx_cap;
    size_t    rle_cap;

    chick_clip_id_t clip_id;
    uint16_t seg_start;
    uint16_t seg_end;       /* exclusive */
    bool     loop;
    bool     finished;

    int32_t  decoded_frame; /* last frame index in idx_buf, -1 if cold */
    uint16_t current_frame;
    float    speed;         /* 0.8f .. 1.5f */
    float    accum_ms;
} chick_player_t;

bool chick_inflate_raw(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);
bool chick_pack_init(chick_pack_t *pack, const uint8_t *data, size_t size);
const chick_clip_meta_t *chick_pack_get_clip(const chick_pack_t *pack, chick_clip_id_t id);
const chick_segment_t *chick_pack_get_segment(const chick_pack_t *pack, chick_clip_id_t id, uint16_t seg_idx);

/* Top-left position on the 410x502 screen so the scaled ground line stays locked to ground_y.
 * Not even-rounded: callers align to even pixels for the CO5300 QSPI window. */
const uint8_t *chick_player_front_buffer(const chick_player_t *pl);
/* Palette of current clip: entry i = RGB565 LE (2 bytes) + A8. */
void chick_pack_screen_pos(const chick_clip_meta_t *clip, int16_t pet_x, int16_t ground_y,
                           int16_t *out_x, int16_t *out_y);

bool chick_player_init(chick_player_t *pl, const chick_pack_t *pack,
                       uint8_t *idx_buf, size_t idx_cap,
                       uint8_t *rgba_buf0, uint8_t *rgba_buf1,
                       uint8_t *rle_buf, size_t rle_cap);

bool chick_player_play_segment(chick_player_t *pl, chick_clip_id_t clip_id,
                               uint16_t seg_idx, float speed, bool loop);

bool chick_player_play_clip(chick_player_t *pl, chick_clip_id_t clip_id,
                            float speed, bool loop);

void chick_player_set_speed(chick_player_t *pl, float speed);

/* Decode target frame into idx_buf and the back RGB565A8 buffer (mirror if clip flag), then swap. */
bool chick_player_decode_frame(chick_player_t *pl, uint16_t target_frame);

/* Advance playback by dt_ms. Returns true if a new frame was decoded into rgb565_buf. */
bool chick_player_tick(chick_player_t *pl, uint32_t dt_ms);

#ifdef __cplusplus
}
#endif
