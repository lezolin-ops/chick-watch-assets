#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_BATTLE_SHEET_COUNT 17u
#define CHICK_BATTLE_W 410
#define CHICK_BATTLE_H 502

enum {
    CHICK_BATTLE_SLOT_CHICK_0 = 0, /* 2-way LRU for chick sheets 2..9 */
    CHICK_BATTLE_SLOT_CHICK_1 = 1,
    CHICK_BATTLE_SLOT_BEETLE_0 = 2, /* direct-mapped beetle sheets 10..13 */
    CHICK_BATTLE_SLOT_BEETLE_1 = 3,
    CHICK_BATTLE_SLOT_BEETLE_2 = 4,
    CHICK_BATTLE_SLOT_BEETLE_3 = 5,
    CHICK_BATTLE_SLOT_ROLL = 6,     /* sheet 14 */
    CHICK_BATTLE_SLOT_VFX_0 = 7,    /* direct-mapped VFX sheets 15..16 */
    CHICK_BATTLE_SLOT_VFX_1 = 8,
    CHICK_BATTLE_SLOT_COUNT = 9
};

enum {
    CHICK_BATTLE_SHEET_BG = 0,
    CHICK_BATTLE_SHEET_SUNBEAMS,
    CHICK_BATTLE_SHEET_S1_IDLE,
    CHICK_BATTLE_SHEET_S1_GUARD,
    CHICK_BATTLE_SHEET_S1_ATTACK,
    CHICK_BATTLE_SHEET_S1_HURT,
    CHICK_BATTLE_SHEET_S2_IDLE,
    CHICK_BATTLE_SHEET_S2_GUARD,
    CHICK_BATTLE_SHEET_S2_ATTACK,
    CHICK_BATTLE_SHEET_S2_ULT,
    CHICK_BATTLE_SHEET_BEETLE_IDLE,
    CHICK_BATTLE_SHEET_BEETLE_WINDUP,
    CHICK_BATTLE_SHEET_BEETLE_ATTACK,
    CHICK_BATTLE_SHEET_BEETLE_HURT,
    CHICK_BATTLE_SHEET_BEETLE_ROLL,
    CHICK_BATTLE_SHEET_VFX_SLASH,
    CHICK_BATTLE_SHEET_VFX_PARRY
};

typedef struct __attribute__((packed)) {
    uint8_t id;
    uint8_t flags; /* 1=RGB565 bg, 2=RGB565A8 overlay, 3=palette+idx+A8 sprite */
    uint16_t w, h, frames, cell_w, cell_h, pal_len;
    uint32_t offset, def_len, raw_len;
    uint8_t pad[6];
} chick_battle_sheet_dir_t;

typedef struct {
    const uint8_t *base;
    size_t size;
    uint16_t sheet_count;
} chick_battle_pack_t;

typedef struct {
    uint8_t flags;
    uint16_t w, h, frames, cell_w, cell_h, pal_count;
    uint8_t *pixels; /* decoded payload owned by the arena */
    uint32_t pixel_bytes;
} chick_battle_sheet_t;

typedef struct {
    chick_battle_sheet_t sheet;
    uint8_t *buf;
    size_t cap;
    int16_t loaded_id; /* -1 when empty */
} chick_battle_slot_t;

typedef struct {
    const chick_battle_pack_t *pack;
    uint16_t *bg_baked; /* pre-composited BG + sunbeams (CHICK_BATTLE_W * CHICK_BATTLE_H RGB565) */
    size_t bg_bytes;
    chick_battle_slot_t slots[CHICK_BATTLE_SLOT_COUNT];
    uint8_t chick_lru_next;
    size_t resident_bytes;
    bool loaded;
} chick_battle_assets_t;

bool chick_battle_pack_init(chick_battle_pack_t *pack, const uint8_t *data, size_t size);
const chick_battle_sheet_dir_t *chick_battle_pack_dir(const chick_battle_pack_t *pack, uint8_t id);

/* Pre-bake background and allocate 4 on-demand sprite cache slots. Safe to call twice. */
bool chick_battle_assets_load(chick_battle_assets_t *assets, const chick_battle_pack_t *pack);
void chick_battle_assets_free(chick_battle_assets_t *assets);
size_t chick_battle_assets_resident_bytes(const chick_battle_assets_t *assets);

/* Return cached sheet for id (2..16), inflating into its slot on demand if needed. */
const chick_battle_sheet_t *chick_battle_assets_get_sheet(chick_battle_assets_t *assets, uint8_t id);

/* Sample a sprite/overlay pixel. Returns false if out of range or fully transparent. */
bool chick_battle_sheet_sample(const chick_battle_sheet_t *sheet, int frame,
                               int x, int y, uint16_t *rgb565, uint8_t *alpha);

#ifdef __cplusplus
}
#endif
