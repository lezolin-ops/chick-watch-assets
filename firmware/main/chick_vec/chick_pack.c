#include "chick_pack.h"
#include "chick_frame_prof.h"
#include <string.h>

#if defined(ESP_PLATFORM)
#include "esp_timer.h"
static uint32_t chick_prof_now_us(void) { return (uint32_t)esp_timer_get_time(); }
#else
#include <time.h>
static uint32_t chick_prof_now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000000ull + (uint64_t)ts.tv_nsec / 1000ull);
}
#endif

#if defined(ESP_PLATFORM)
#include "esp_attr.h"
#include "miniz.h"
/* tinfl_decompressor is ~11 KB; tinfl_decompress_mem_to_mem allocates it on the
 * caller's stack and overflows ESP-IDF main_task (3.5 KB) / LVGL task stacks.
 * Keep one reusable instance in PSRAM BSS (all callers run under the LVGL lock). */
static EXT_RAM_BSS_ATTR tinfl_decompressor s_tinfl;
#else
#include <zlib.h>
#endif

bool chick_inflate_raw(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len)
{
    bool profiling = chick_frame_prof_enabled();
    uint32_t t0 = profiling ? chick_prof_now_us() : 0;
    bool ok;
#if defined(ESP_PLATFORM)
    tinfl_init(&s_tinfl);
    size_t in_bytes = src_len;
    size_t out_bytes = dst_len;
    tinfl_status status = tinfl_decompress(&s_tinfl, src, &in_bytes,
                                           dst, dst, &out_bytes,
                                           TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    ok = (status == TINFL_STATUS_DONE) && (out_bytes == dst_len);
#else
    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = (Bytef *)src;
    strm.avail_in = (uInt)src_len;
    strm.next_out = (Bytef *)dst;
    strm.avail_out = (uInt)dst_len;
    if (inflateInit2(&strm, -15) != Z_OK) {
        ok = false;
    } else {
        int ret = inflate(&strm, Z_FINISH);
        size_t out_n = strm.total_out;
        inflateEnd(&strm);
        ok = (ret == Z_STREAM_END) && (out_n == dst_len);
    }
#endif
    if (profiling) chick_frame_prof_note_decode_us(chick_prof_now_us() - t0);
    return ok;
}

static bool delta_rle_decode(const uint8_t *blob, size_t blob_len,
                             uint8_t *dst, size_t expected_px, bool is_keyframe)
{
    size_t i = 0;
    size_t pos = 0;
    while (i < blob_len) {
        uint8_t ctrl = blob[i++];
        if (ctrl < 0x7Fu) {
            if (is_keyframe) return false;
            pos += (size_t)ctrl + 1u;
        } else if (ctrl == 0x7Fu) {
            if (is_keyframe || i + 2u > blob_len) return false;
            uint16_t sl = (uint16_t)blob[i] | ((uint16_t)blob[i + 1] << 8);
            i += 2u;
            pos += sl;
        } else if (ctrl < 0xC0u) {
            size_t rl = (size_t)(ctrl & 0x3Fu) + 2u;
            if (i >= blob_len || pos + rl > expected_px) return false;
            uint8_t val = blob[i++];
            memset(dst + pos, val, rl);
            pos += rl;
        } else {
            size_t ll = (size_t)(ctrl & 0x3Fu) + 1u;
            if (i + ll > blob_len || pos + ll > expected_px) return false;
            memcpy(dst + pos, blob + i, ll);
            i += ll;
            pos += ll;
        }
    }
    return pos == expected_px;
}

bool chick_pack_init(chick_pack_t *pack, const uint8_t *data, size_t size)
{
    if (!pack || !data || size < sizeof(chick_pack_header_t)) return false;
    const chick_pack_header_t *hdr = (const chick_pack_header_t *)data;
    if (hdr->magic != CHICK_ASSET_MAGIC || hdr->version != CHICK_ASSET_VERSION) return false;
    if (hdr->total_size > size) return false;
    size_t tbl_end = sizeof(chick_pack_header_t) + (size_t)hdr->clip_count * sizeof(chick_clip_meta_t);
    if (tbl_end > size) return false;

    pack->base = data;
    pack->size = size;
    pack->hdr = hdr;
    pack->clips = (const chick_clip_meta_t *)(data + sizeof(chick_pack_header_t));
    return true;
}

const chick_clip_meta_t *chick_pack_get_clip(const chick_pack_t *pack, chick_clip_id_t id)
{
    if (!pack || !pack->clips || (uint16_t)id >= pack->hdr->clip_count) return NULL;
    return &pack->clips[(uint16_t)id];
}

const chick_segment_t *chick_pack_get_segment(const chick_pack_t *pack, chick_clip_id_t id, uint16_t seg_idx)
{
    const chick_clip_meta_t *clip = chick_pack_get_clip(pack, id);
    if (!clip || seg_idx >= clip->seg_count) return NULL;
    const chick_segment_t *segs = (const chick_segment_t *)(pack->base + clip->seg_table_offset);
    return &segs[seg_idx];
}

void chick_pack_screen_pos(const chick_clip_meta_t *clip, int16_t pet_x, int16_t ground_y,
                           int16_t *out_x, int16_t *out_y)
{
    if (!clip || !out_x || !out_y) return;
    /* crop_x of walk_left is already mirrored by the exporter: src_w - (crop_x + crop_w) */
    int16_t canvas_x0 = (int16_t)(pet_x - (CHICK_SRC_CANVAS_W / 2));
    int16_t canvas_y0 = (int16_t)(ground_y - CHICK_SRC_GROUND_Y);
    *out_x = (int16_t)(canvas_x0 + (int16_t)clip->crop_x);
    *out_y = (int16_t)(canvas_y0 + (int16_t)clip->crop_y);
}

const uint8_t *chick_player_front_buffer(const chick_player_t *pl)
{
    return pl ? pl->rgba_buf[pl->front] : NULL;
}

bool chick_player_init(chick_player_t *pl, const chick_pack_t *pack,
                       uint8_t *idx_buf, size_t idx_cap,
                       uint8_t *rgba_buf0, uint8_t *rgba_buf1,
                       uint8_t *rle_buf, size_t rle_cap)
{
    if (!pl || !pack || !idx_buf || !rgba_buf0 || !rgba_buf1 || !rle_buf) return false;
    if (idx_cap < pack->hdr->max_frame_px || rle_cap < pack->hdr->max_rle_buf) return false;
    memset(pl, 0, sizeof(*pl));
    pl->pack = pack;
    pl->idx_buf = idx_buf;
    pl->rgba_buf[0] = rgba_buf0;
    pl->rgba_buf[1] = rgba_buf1;
    pl->front = 0;
    pl->rle_buf = rle_buf;
    pl->idx_cap = idx_cap;
    pl->rle_cap = rle_cap;
    pl->decoded_frame = -1;
    pl->speed = 1.0f;
    return true;
}

static float clamp_speed(float s)
{
    if (s < 0.8f) return 0.8f;
    if (s > 1.5f) return 1.5f;
    return s;
}

bool chick_player_play_segment(chick_player_t *pl, chick_clip_id_t clip_id,
                               uint16_t seg_idx, float speed, bool loop)
{
    const chick_clip_meta_t *clip = chick_pack_get_clip(pl->pack, clip_id);
    const chick_segment_t *seg = chick_pack_get_segment(pl->pack, clip_id, seg_idx);
    if (!clip || !seg) return false;

    pl->clip_id = clip_id;
    pl->seg_start = seg->start_frame;
    pl->seg_end = (uint16_t)(seg->start_frame + seg->frame_count);
    pl->loop = loop;
    pl->finished = false;
    pl->speed = clamp_speed(speed);
    pl->accum_ms = 0.0f;
    pl->decoded_frame = -1;
    pl->current_frame = pl->seg_start;
    return chick_player_decode_frame(pl, pl->current_frame);
}

bool chick_player_play_clip(chick_player_t *pl, chick_clip_id_t clip_id,
                            float speed, bool loop)
{
    const chick_clip_meta_t *clip = chick_pack_get_clip(pl->pack, clip_id);
    if (!clip) return false;
    pl->clip_id = clip_id;
    pl->seg_start = 0;
    pl->seg_end = clip->frame_count;
    pl->loop = loop;
    pl->finished = false;
    pl->speed = clamp_speed(speed);
    pl->accum_ms = 0.0f;
    pl->decoded_frame = -1;
    pl->current_frame = 0;
    return chick_player_decode_frame(pl, 0);
}

void chick_player_set_speed(chick_player_t *pl, float speed)
{
    if (pl) pl->speed = clamp_speed(speed);
}

static bool apply_single_frame_idx(chick_player_t *pl, const chick_clip_meta_t *clip, uint16_t fi)
{
    const chick_frame_entry_t *ftbl = (const chick_frame_entry_t *)(pl->pack->base + clip->frame_table_offset);
    const chick_frame_entry_t *fe = &ftbl[fi];
    const uint8_t *payload = pl->pack->base + fe->data_offset;
    bool is_kf = (fe->flags & CHICK_FRAME_FLAG_KEYFRAME) != 0;
    bool is_defl = (fe->flags & CHICK_FRAME_FLAG_DEFLATE) != 0;
    size_t expected_px = (size_t)clip->crop_w * (size_t)clip->crop_h;

    const uint8_t *rle_ptr = payload;
    size_t rle_len = fe->data_size;
    if (is_defl) {
        if (fe->raw_rle_size > pl->rle_cap) return false;
        if (!chick_inflate_raw(payload, fe->data_size, pl->rle_buf, fe->raw_rle_size)) return false;
        rle_ptr = pl->rle_buf;
        rle_len = fe->raw_rle_size;
    }
    return delta_rle_decode(rle_ptr, rle_len, pl->idx_buf, expected_px, is_kf);
}

bool chick_player_decode_frame(chick_player_t *pl, uint16_t target_frame)
{
    const chick_clip_meta_t *clip = chick_pack_get_clip(pl->pack, pl->clip_id);
    if (!clip || target_frame >= clip->frame_count) return false;

    const chick_frame_entry_t *ftbl = (const chick_frame_entry_t *)(pl->pack->base + clip->frame_table_offset);
    uint16_t start_f = target_frame;

    if (pl->decoded_frame >= 0 && (uint16_t)pl->decoded_frame == target_frame) {
        /* Already decoded */
    } else if (pl->decoded_frame >= 0 && target_frame > (uint16_t)pl->decoded_frame &&
               !(ftbl[target_frame].flags & CHICK_FRAME_FLAG_KEYFRAME)) {
        /* Advance delta chain from decoded_frame + 1 */
        start_f = (uint16_t)(pl->decoded_frame + 1);
        for (uint16_t f = start_f; f <= target_frame; ++f) {
            if (!apply_single_frame_idx(pl, clip, f)) return false;
        }
    } else {
        /* Walk back to nearest keyframe <= target_frame */
        while (start_f > 0 && !(ftbl[start_f].flags & CHICK_FRAME_FLAG_KEYFRAME)) {
            start_f--;
        }
        for (uint16_t f = start_f; f <= target_frame; ++f) {
            if (!apply_single_frame_idx(pl, clip, f)) return false;
        }
    }
    pl->decoded_frame = (int32_t)target_frame;
    pl->current_frame = target_frame;

    /* Expand Indexed-8 -> LVGL RGB565A8 (colour plane w*h*2 bytes, then A8 plane w*h),
     * written into the back buffer, with optional horizontal mirror (walk_left). */
    const uint8_t *pal = pl->pal_override ? pl->pal_override : (pl->pack->base + clip->palette_offset);
    const uint16_t w = clip->crop_w;
    const uint16_t h = clip->crop_h;
    const bool mirror = (clip->flags & CHICK_CLIP_FLAG_MIRROR_X) != 0;
    const uint8_t back = (uint8_t)(pl->front ^ 1u);
    uint8_t *colour = pl->rgba_buf[back];
    uint8_t *alpha = colour + (size_t)w * (size_t)h * 2u;

    for (uint16_t y = 0; y < h; ++y) {
        const uint8_t *src_row = pl->idx_buf + (size_t)y * w;
        uint8_t *c_row = colour + (size_t)y * w * 2u;
        uint8_t *a_row = alpha + (size_t)y * w;
        for (uint16_t x = 0; x < w; ++x) {
            uint8_t pi = src_row[x];
            uint16_t dx = mirror ? (uint16_t)(w - 1u - x) : x;
            c_row[dx * 2u] = pal[pi * 3u];
            c_row[dx * 2u + 1u] = pal[pi * 3u + 1u];
            a_row[dx] = pal[pi * 3u + 2u];
        }
    }
    pl->front = back;
    return true;
}

bool chick_player_tick(chick_player_t *pl, uint32_t dt_ms)
{
    if (!pl || !pl->pack || pl->finished) return false;
    const chick_clip_meta_t *clip = chick_pack_get_clip(pl->pack, pl->clip_id);
    if (!clip || clip->frame_ms == 0) return false;

    pl->accum_ms += (float)dt_ms * pl->speed;
    float fms = (float)clip->frame_ms;
    if (pl->accum_ms < fms) return false;

    uint32_t advance = (uint32_t)(pl->accum_ms / fms);
    pl->accum_ms -= (float)advance * fms;

    uint32_t next = (uint32_t)pl->current_frame + advance;
    if (next >= pl->seg_end) {
        if (pl->loop) {
            uint32_t seg_len = (uint32_t)(pl->seg_end - pl->seg_start);
            next = pl->seg_start + ((next - pl->seg_start) % seg_len);
        } else {
            next = (uint32_t)(pl->seg_end - 1u);
            pl->finished = true;
            if ((uint16_t)next == pl->current_frame) return false;
        }
    }
    return chick_player_decode_frame(pl, (uint16_t)next);
}
