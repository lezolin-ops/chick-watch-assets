#include "chick_battle_pack.h"
#include "chick_pack.h"

#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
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

void chick_battle_assets_free(chick_battle_assets_t *assets)
{
    if (!assets) return;
    if (assets->arena) battle_free(assets->arena);
    memset(assets, 0, sizeof(*assets));
}

size_t chick_battle_assets_resident_bytes(const chick_battle_assets_t *assets)
{
    return (assets && assets->loaded) ? assets->arena_bytes : 0u;
}

bool chick_battle_assets_load(chick_battle_assets_t *assets, const chick_battle_pack_t *pack)
{
    if (!assets || !pack || !pack->base) return false;
    if (assets->loaded) return true;
    memset(assets, 0, sizeof(*assets));

    size_t need = 0;
    for (uint8_t i = 0; i < CHICK_BATTLE_SHEET_COUNT; ++i) {
        const chick_battle_sheet_dir_t *d = chick_battle_pack_dir(pack, i);
        if (!d) return false;
        need += d->raw_len;
    }
    assets->arena = (uint8_t *)battle_alloc(need);
    if (!assets->arena) return false;
    assets->arena_bytes = need;

    size_t cursor = 0;
    for (uint8_t i = 0; i < CHICK_BATTLE_SHEET_COUNT; ++i) {
        const chick_battle_sheet_dir_t *d = chick_battle_pack_dir(pack, i);
        uint8_t *dst = assets->arena + cursor;
        if (!chick_inflate_raw(pack->base + d->offset, d->def_len, dst, d->raw_len)) {
            chick_battle_assets_free(assets);
            return false;
        }
        chick_battle_sheet_t *s = &assets->sheets[i];
        s->flags = d->flags;
        s->w = d->w;
        s->h = d->h;
        s->frames = d->frames;
        s->cell_w = d->cell_w;
        s->cell_h = d->cell_h;
        s->pal_count = (d->flags == 3u) ? 256u : 0u;
        s->pixels = dst;
        s->pixel_bytes = d->raw_len;
        cursor += d->raw_len;
    }
    assets->arena_used = cursor;
    assets->loaded = true;
    return true;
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
