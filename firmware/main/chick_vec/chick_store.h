#pragma once
/* Lightweight persistent chick care state (food level, catch combo record,
 * daily step-milestone grain rewards). Pure C core for host testing + NVS on ESP32. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "nvs.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_STORE_VERSION         2u
#define CHICK_STORE_VERSION_V1      1u
#define CHICK_STORE_NVS_NS          "pet_chick"
#define CHICK_STORE_NVS_KEY         "state_v1"
#define CHICK_STORE_STEP_MILESTONE  1000u

typedef struct {
    uint8_t  version;
    uint8_t  food_level;       /* 0..3, synced with chick_feed_t.food_level */
    uint8_t  best_catch_combo; /* 0..5 */
    uint8_t  reward_steps_k;   /* highest 1,000-step milestone credited on reward_day */
    uint32_t reward_day;       /* YYYYMMDD */
    uint32_t total_feeds;
    uint32_t total_catches;
    uint8_t  fur_id;           /* 0..2 (CHICK_FUR_*) */
    uint8_t  hat_id;           /* 0..4 (CHICK_HAT_*) */
    uint8_t  neck_id;          /* 0..4 (CHICK_NECK_*) */
    uint8_t  wd_pad;
} chick_store_t;

typedef enum {
    CHICK_SEASON_SPRING = 0, /* Mar-May */
    CHICK_SEASON_SUMMER = 1, /* Jun-Aug (default layered meadow) */
    CHICK_SEASON_AUTUMN = 2, /* Sep-Nov */
    CHICK_SEASON_WINTER = 3, /* Dec-Feb */
} chick_season_t;

static inline chick_season_t chick_season_from_month(int month_1_12)
{
    if (month_1_12 >= 3 && month_1_12 <= 5) return CHICK_SEASON_SPRING;
    if (month_1_12 >= 6 && month_1_12 <= 8) return CHICK_SEASON_SUMMER;
    if (month_1_12 >= 9 && month_1_12 <= 11) return CHICK_SEASON_AUTUMN;
    if (month_1_12 == 12 || month_1_12 == 1 || month_1_12 == 2) return CHICK_SEASON_WINTER;
    return CHICK_SEASON_SUMMER;
}

static inline void chick_store_init(chick_store_t *st)
{
    memset(st, 0, sizeof(*st));
    st->version = CHICK_STORE_VERSION;
    st->food_level = 1u; /* Start with 1 meal in bowl so first coop visit feels welcoming */
}

static inline bool chick_store_valid(const chick_store_t *st)
{
    return st && (st->version == CHICK_STORE_VERSION || st->version == CHICK_STORE_VERSION_V1) &&
           st->food_level <= 3u && st->best_catch_combo <= 5u &&
           st->fur_id <= 2u && st->hat_id <= 4u && st->neck_id <= 4u;
}

static inline bool chick_store_set_wardrobe(chick_store_t *st, uint8_t fur, uint8_t hat, uint8_t neck)
{
    if (!st) return false;
    if (fur > 2u) fur = 0u;
    if (hat > 4u) hat = 0u;
    if (neck > 4u) neck = 0u;
    bool changed = (st->fur_id != fur || st->hat_id != hat || st->neck_id != neck);
    st->fur_id = fur;
    st->hat_id = hat;
    st->neck_id = neck;
    return changed;
}

/* Credit +1 bowl grain for each newly crossed 1,000-step milestone on the same day.
 * Returns true if persisted state changed. */
static inline bool chick_store_apply_steps(chick_store_t *st, uint32_t day_yyyymmdd,
                                           uint32_t steps, uint8_t *out_bonus_food)
{
    if (out_bonus_food) *out_bonus_food = 0;
    if (!st || day_yyyymmdd == 0) return false;

    uint32_t k32 = steps / CHICK_STORE_STEP_MILESTONE;
    uint8_t k = (uint8_t)(k32 > 255u ? 255u : k32);

    if (st->reward_day != day_yyyymmdd) {
        /* First observation of a new day establishes baseline without retroactive flood. */
        st->reward_day = day_yyyymmdd;
        st->reward_steps_k = k;
        return true;
    }
    if (k <= st->reward_steps_k) return false;

    uint8_t earned = (uint8_t)(k - st->reward_steps_k);
    st->reward_steps_k = k;
    uint8_t prev = st->food_level;
    uint8_t next = (uint8_t)(prev + earned);
    if (next > 3u) next = 3u;
    st->food_level = next;
    if (out_bonus_food) *out_bonus_food = (uint8_t)(next - prev);
    return true;
}

static inline bool chick_store_set_food(chick_store_t *st, uint8_t food_level, bool user_added)
{
    if (!st) return false;
    if (food_level > 3u) food_level = 3u;
    bool changed = (st->food_level != food_level) || user_added;
    st->food_level = food_level;
    if (user_added) st->total_feeds++;
    return changed;
}

static inline bool chick_store_record_catch(chick_store_t *st, uint8_t combo)
{
    if (!st) return false;
    if (combo > 5u) combo = 5u;
    st->total_catches++;
    if (combo > st->best_catch_combo) st->best_catch_combo = combo;
    return true;
}

#ifdef ESP_PLATFORM
static inline void chick_store_load_nvs(chick_store_t *st)
{
    chick_store_init(st);
    nvs_handle_t nvs;
    if (nvs_open(CHICK_STORE_NVS_NS, NVS_READONLY, &nvs) != ESP_OK) return;
    chick_store_t loaded;
    memset(&loaded, 0, sizeof(loaded));
    size_t sz = sizeof(loaded);
    if (nvs_get_blob(nvs, CHICK_STORE_NVS_KEY, &loaded, &sz) == ESP_OK &&
        (sz == sizeof(loaded) || (sz == 16u && loaded.version == CHICK_STORE_VERSION_V1)) &&
        chick_store_valid(&loaded)) {
        loaded.version = CHICK_STORE_VERSION;
        *st = loaded;
    }
    nvs_close(nvs);
}

static inline void chick_store_save_nvs(const chick_store_t *st)
{
    if (!chick_store_valid(st)) return;
    nvs_handle_t nvs;
    if (nvs_open(CHICK_STORE_NVS_NS, NVS_READWRITE, &nvs) != ESP_OK) return;
    if (nvs_set_blob(nvs, CHICK_STORE_NVS_KEY, st, sizeof(*st)) == ESP_OK) {
        nvs_commit(nvs);
    }
    nvs_close(nvs);
}
#else
static inline void chick_store_load_nvs(chick_store_t *st) { chick_store_init(st); }
static inline void chick_store_save_nvs(const chick_store_t *st) { (void)st; }
#endif

#ifdef __cplusplus
}
#endif
