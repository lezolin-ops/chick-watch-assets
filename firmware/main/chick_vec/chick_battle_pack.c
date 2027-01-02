#include "chick_battle_pack.h"
#include "chick_pack.h"

#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "chick_frame_prof.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#define battle_alloc(n) heap_caps_malloc((n), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define battle_free(p) heap_caps_free(p)
#else
#define battle_alloc(n) malloc(n)
#define battle_free(p) free(p)
#endif

bool chick_battle_pack_init(chick_battle_pack_t *pack, const uint8_t *data, size_t size)
{
    if (!pack || !data || size < 16u + 32u * CHICK_BATTLE_SHEET_COUNT) return false;
    if (memcmp(data, "BTL1", 4) != 0) return false;
    uint16_t version, count;
    uint32_t total;
    memcpy(&version, data + 4, 2);
    memcpy(&count, data + 6, 2);
    memcpy(&total, data + 8, 4);
    if (version != 1u || count != CHICK_BATTLE_SHEET_COUNT || total != size) return false;
    pack->base = data;
    pack->size = size;
    pack->sheet_count = count;
    for (uint16_t i = 0; i < count; ++i) {
        const chick_battle_sheet_dir_t *d = chick_battle_pack_dir(pack, (uint8_t)i);
        if (!d || d->id != i) return false;
        if (d->offset + d->def_len > size) return false;
        if (d->w == 0 || d->h == 0 || d->frames == 0) return false;
    }
    return true;
}

const chick_battle_sheet_dir_t *chick_battle_pack_dir(const chick_battle_pack_t *pack, uint8_t id)
{
    if (!pack || !pack->base || id >= pack->sheet_count) return NULL;
    return (const chick_battle_sheet_dir_t *)(pack->base + 16u + (size_t)id * 32u);
}

static uint16_t blend565_pack(uint16_t dst, uint16_t src, uint8_t a)
{
    if (a >= 250) return src;
    if (a == 0) return dst;
    uint32_t sr = (src >> 11) & 31, sg = (src >> 5) & 63, sb = src & 31;
    uint32_t dr = (dst >> 11) & 31, dg = (dst >> 5) & 63, db = dst & 31;
    uint32_t r = (sr * a + dr * (255 - a)) / 255;
    uint32_t g = (sg * a + dg * (255 - a)) / 255;
    uint32_t b = (sb * a + db * (255 - a)) / 255;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static int sheet_direct_slot(uint8_t id)
{
    if (id >= CHICK_BATTLE_SHEET_BEETLE_IDLE && id <= CHICK_BATTLE_SHEET_BEETLE_HURT)
        return CHICK_BATTLE_SLOT_BEETLE_0 + (id - CHICK_BATTLE_SHEET_BEETLE_IDLE);
    if (id == CHICK_BATTLE_SHEET_BEETLE_ROLL)
        return CHICK_BATTLE_SLOT_ROLL;
    if (id == CHICK_BATTLE_SHEET_VFX_SLASH)
        return CHICK_BATTLE_SLOT_VFX_0;
    if (id == CHICK_BATTLE_SHEET_VFX_PARRY)
        return CHICK_BATTLE_SLOT_VFX_1;
    return -1;
}

void chick_battle_assets_free(chick_battle_assets_t *assets)
{
    if (!assets) return;
    if (assets->bg_baked) battle_free(assets->bg_baked);
    for (int s = 0; s < CHICK_BATTLE_SLOT_COUNT; ++s) {
        if (assets->slots[s].buf) battle_free(assets->slots[s].buf);
    }
    memset(assets, 0, sizeof(*assets));
}

size_t chick_battle_assets_resident_bytes(const chick_battle_assets_t *assets)
{
    return (assets && assets->loaded) ? assets->resident_bytes : 0u;
}

bool chick_battle_assets_load(chick_battle_assets_t *assets, const chick_battle_pack_t *pack)
{
    if (!assets || !pack || !pack->base) return false;
    if (assets->loaded) return true;
    memset(assets, 0, sizeof(*assets));

    const chick_battle_sheet_dir_t *d_bg = chick_battle_pack_dir(pack, CHICK_BATTLE_SHEET_BG);
    const chick_battle_sheet_dir_t *d_sun = chick_battle_pack_dir(pack, CHICK_BATTLE_SHEET_SUNBEAMS);
    const size_t bg_px = (size_t)CHICK_BATTLE_W * (size_t)CHICK_BATTLE_H;
    const size_t bg_bytes = bg_px * 2u;
    if (!d_bg || !d_sun || d_bg->flags != 1u || d_sun->flags != 2u) return false;
    if (d_bg->raw_len != bg_bytes || d_sun->raw_len != bg_px * 3u) return false;

    /* 1. Pre-composite BG + sunbeams into one RGB565 buffer, then release sunbeams immediately. */
    assets->bg_baked = (uint16_t *)battle_alloc(bg_bytes);
    if (!assets->bg_baked) return false;
    assets->bg_bytes = bg_bytes;
    if (!chick_inflate_raw(pack->base + d_bg->offset, d_bg->def_len,
                           (uint8_t *)assets->bg_baked, d_bg->raw_len)) {
        chick_battle_assets_free(assets);
        return false;
    }

    uint8_t *sun_tmp = (uint8_t *)battle_alloc(d_sun->raw_len);
    if (!sun_tmp) {
        chick_battle_assets_free(assets);
        return false;
    }
    bool sun_ok = chick_inflate_raw(pack->base + d_sun->offset, d_sun->def_len,
                                    sun_tmp, d_sun->raw_len);
    if (sun_ok) {
        for (size_t i = 0; i < bg_px; ++i) {
            uint8_t sa = sun_tmp[i * 3u + 2u];
            if (sa == 0) continue;
            uint16_t sc = (uint16_t)(sun_tmp[i * 3u] | ((uint16_t)sun_tmp[i * 3u + 1u] << 8));
            assets->bg_baked[i] = blend565_pack(assets->bg_baked[i], sc, sa);
        }
    }
    battle_free(sun_tmp);
    if (!sun_ok) {
        chick_battle_assets_free(assets);
        return false;
    }

    /* 2. Allocate 9 cache slots (2-way chick LRU + direct-mapped beetle/roll/vfx). */
    size_t slot_cap[CHICK_BATTLE_SLOT_COUNT] = {0};
    for (uint8_t id = CHICK_BATTLE_SHEET_S1_IDLE; id < CHICK_BATTLE_SHEET_COUNT; ++id) {
        const chick_battle_sheet_dir_t *d = chick_battle_pack_dir(pack, id);
        if (!d) {
            chick_battle_assets_free(assets);
            return false;
        }
        if (id <= CHICK_BATTLE_SHEET_S2_ULT) {
            if (d->raw_len > slot_cap[CHICK_BATTLE_SLOT_CHICK_0]) {
                slot_cap[CHICK_BATTLE_SLOT_CHICK_0] = d->raw_len;
                slot_cap[CHICK_BATTLE_SLOT_CHICK_1] = d->raw_len;
            }
        } else {
            int slot = sheet_direct_slot(id);
            if (slot < 0) {
                chick_battle_assets_free(assets);
                return false;
            }
            if (d->raw_len > slot_cap[slot]) slot_cap[slot] = d->raw_len;
        }
    }

    size_t total_resident = bg_bytes;
    for (int s = 0; s < CHICK_BATTLE_SLOT_COUNT; ++s) {
        if (slot_cap[s] == 0) {
            chick_battle_assets_free(assets);
            return false;
        }
        assets->slots[s].buf = (uint8_t *)battle_alloc(slot_cap[s]);
        if (!assets->slots[s].buf) {
            chick_battle_assets_free(assets);
            return false;
        }
        assets->slots[s].cap = slot_cap[s];
        assets->slots[s].loaded_id = -1;
        total_resident += slot_cap[s];
    }

    assets->pack = pack;
    assets->resident_bytes = total_resident;
    assets->loaded = true;
    return true;
}

const chick_battle_sheet_t *chick_battle_assets_get_sheet(chick_battle_assets_t *assets, uint8_t id)
{
    if (!assets || !assets->loaded || !assets->pack) return NULL;

    chick_battle_slot_t *slot = NULL;
    if (id >= CHICK_BATTLE_SHEET_S1_IDLE && id <= CHICK_BATTLE_SHEET_S2_ULT) {
        if (assets->slots[CHICK_BATTLE_SLOT_CHICK_0].loaded_id == (int16_t)id) {
            assets->chick_lru_next = 1;
            return &assets->slots[CHICK_BATTLE_SLOT_CHICK_0].sheet;
        }
        if (assets->slots[CHICK_BATTLE_SLOT_CHICK_1].loaded_id == (int16_t)id) {
            assets->chick_lru_next = 0;
            return &assets->slots[CHICK_BATTLE_SLOT_CHICK_1].sheet;
        }
        int victim = assets->chick_lru_next & 1u;
        assets->chick_lru_next = (uint8_t)(victim ^ 1);
        slot = &assets->slots[CHICK_BATTLE_SLOT_CHICK_0 + victim];
    } else {
        int slot_idx = sheet_direct_slot(id);
        if (slot_idx < 0) return NULL;
        slot = &assets->slots[slot_idx];
        if (slot->loaded_id == (int16_t)id) return &slot->sheet;
    }

    const chick_battle_sheet_dir_t *d = chick_battle_pack_dir(assets->pack, id);
    if (!d || d->raw_len > slot->cap) return NULL;
#ifdef ESP_PLATFORM
    int64_t t0 = chick_frame_prof_enabled() ? esp_timer_get_time() : 0;
#endif
    if (!chick_inflate_raw(assets->pack->base + d->offset, d->def_len, slot->buf, d->raw_len)) {
        slot->loaded_id = -1;
        return NULL;
    }
#ifdef ESP_PLATFORM
    if (t0) chick_frame_prof_note_decode_us((uint32_t)(esp_timer_get_time() - t0));
#endif

    chick_battle_sheet_t *s = &slot->sheet;
    s->flags = d->flags;
    s->w = d->w;
    s->h = d->h;
    s->frames = d->frames;
    s->cell_w = d->cell_w;
    s->cell_h = d->cell_h;
    s->pal_count = (d->flags == 3u) ? 256u : 0u;
    s->pixels = slot->buf;
    s->pixel_bytes = d->raw_len;
    slot->loaded_id = (int16_t)id;
    return s;
}

bool chick_battle_sheet_sample(const chick_battle_sheet_t *sheet, int frame,
                               int x, int y, uint16_t *rgb565, uint8_t *alpha)
{
    if (!sheet || !sheet->pixels || !rgb565 || !alpha) return false;
    if (frame < 0 || frame >= (int)sheet->frames) return false;
    if (x < 0 || y < 0 || x >= (int)sheet->cell_w || y >= (int)sheet->cell_h) return false;
    int sx = frame * (int)sheet->cell_w + x;
    int sy = y;
    if (sx < 0 || sy < 0 || sx >= (int)sheet->w || sy >= (int)sheet->h) return false;
    size_t pi = (size_t)sy * sheet->w + (size_t)sx;

    if (sheet->flags == 1u) {
        const uint8_t *p = sheet->pixels + pi * 2u;
        *rgb565 = (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
        *alpha = 255;
        return true;
    }
    if (sheet->flags == 2u) {
        const uint8_t *p = sheet->pixels + pi * 3u;
        *alpha = p[2];
        if (*alpha == 0) return false;
        *rgb565 = (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
        return true;
    }
    if (sheet->flags == 3u) {
        const uint8_t *pal = sheet->pixels;
        const uint8_t *idx = pal + (size_t)sheet->pal_count * 2u;
        size_t px = (size_t)sheet->w * sheet->h;
        uint8_t a = idx[px + pi];
        if (a == 0) return false;
        uint8_t id = idx[pi];
        *rgb565 = (uint16_t)(pal[id * 2u] | ((uint16_t)pal[id * 2u + 1u] << 8));
        *alpha = a;
        return true;
    }
    return false;
}
