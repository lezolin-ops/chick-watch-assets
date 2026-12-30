/* Single-PSRAM-buffer CBG1 background loader & seasonal/coop layer switcher. */
#include "chick_bg.h"
#include "chick_pack.h"

#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_log.h"
#define bg_alloc(n) heap_caps_malloc((n), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define bg_free(p) heap_caps_free(p)
static const char *TAG = "chick_bg";
extern const uint8_t bg_coop_sleep_bin_start[]    asm("_binary_bg_coop_sleep_bin_start");
extern const uint8_t bg_coop_sleep_bin_end[]      asm("_binary_bg_coop_sleep_bin_end");
extern const uint8_t bg_coop_day_bin_start[]      asm("_binary_bg_coop_day_bin_start");
extern const uint8_t bg_coop_day_bin_end[]        asm("_binary_bg_coop_day_bin_end");
extern const uint8_t bg_spring_sakura_bin_start[] asm("_binary_bg_spring_sakura_bin_start");
extern const uint8_t bg_spring_sakura_bin_end[]   asm("_binary_bg_spring_sakura_bin_end");
extern const uint8_t bg_autumn_maple_bin_start[]  asm("_binary_bg_autumn_maple_bin_start");
extern const uint8_t bg_autumn_maple_bin_end[]    asm("_binary_bg_autumn_maple_bin_end");
extern const uint8_t bg_winter_snow_bin_start[]   asm("_binary_bg_winter_snow_bin_start");
extern const uint8_t bg_winter_snow_bin_end[]     asm("_binary_bg_winter_snow_bin_end");
#else
#include <stdio.h>
#define bg_alloc(n) malloc(n)
#define bg_free(p) free(p)
#define ESP_LOGI(tag, ...) do { printf(__VA_ARGS__); puts(""); } while (0)
#define ESP_LOGE(tag, ...) do { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } while (0)
#endif

#ifndef WATCH_OPT_SCENE
#define WATCH_OPT_SCENE 1
#endif

#ifndef ESP_PLATFORM
uint8_t *chick_bg_read_host_asset(const char *name, size_t *len)
{
    char path[2048];
    if (snprintf(path, sizeof(path), "%s/%s", CHICK_PREVIEW_ASSET_DIR, name) >= (int)sizeof(path)) return NULL;
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long size = ftell(fp);
    if (size <= 0 || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return NULL; }
    uint8_t *data = malloc((size_t)size);
    if (!data || fread(data, 1, (size_t)size, fp) != (size_t)size) { free(data); fclose(fp); return NULL; }
    fclose(fp);
    *len = (size_t)size;
    return data;
}
#endif

static bool decode_cbg1_into(chick_bg_t *bg, const uint8_t *src, size_t len)
{
    if (!src || len < 16 || memcmp(src, "CBG1", 4) != 0) return false;
    uint16_t w, h;
    uint32_t raw_len, def_len;
    memcpy(&w, src + 4, 2);
    memcpy(&h, src + 6, 2);
    memcpy(&raw_len, src + 8, 4);
    memcpy(&def_len, src + 12, 4);
    if (w != 410 || h != 502 || raw_len != (uint32_t)w * h * 2u || 16u + def_len > len) return false;
    if (!bg->pixels) {
        bg->pixels = bg_alloc(raw_len);
        if (!bg->pixels) return false;
    }
    bool held = bg->cpu_acquire ? bg->cpu_acquire() : false;
    bool ok = chick_inflate_raw(src + 16, def_len, bg->pixels, raw_len);
    if (bg->cpu_release) bg->cpu_release(held);
    if (!ok) {
        ESP_LOGE(TAG, "CBG1 inflate failed");
        return false;
    }
    memset(&bg->dsc, 0, sizeof(bg->dsc));
    bg->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    bg->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    bg->dsc.header.w = w;
    bg->dsc.header.h = h;
    bg->dsc.header.stride = (uint32_t)w * 2u;
    bg->dsc.data_size = raw_len;
    bg->dsc.data = bg->pixels;
    return true;
}

static bool load_cbg1_slot(chick_bg_t *bg, chick_bg_id_t id)
{
    bool ok = false;
#ifdef ESP_PLATFORM
    const uint8_t *start = NULL, *end = NULL;
    switch (id) {
    case CHICK_BG_COOP_NIGHT:    start = bg_coop_sleep_bin_start;    end = bg_coop_sleep_bin_end; break;
    case CHICK_BG_COOP_DAY:      start = bg_coop_day_bin_start;      end = bg_coop_day_bin_end; break;
    case CHICK_BG_SPRING_SAKURA: start = bg_spring_sakura_bin_start; end = bg_spring_sakura_bin_end; break;
    case CHICK_BG_AUTUMN_MAPLE:  start = bg_autumn_maple_bin_start;  end = bg_autumn_maple_bin_end; break;
    case CHICK_BG_WINTER_SNOW:   start = bg_winter_snow_bin_start;   end = bg_winter_snow_bin_end; break;
    default: return false;
    }
    ok = decode_cbg1_into(bg, start, (size_t)(end - start));
#else
    const char *fname = NULL;
    switch (id) {
    case CHICK_BG_COOP_NIGHT:    fname = "bg_coop_sleep.bin"; break;
    case CHICK_BG_COOP_DAY:      fname = "bg_coop_day.bin"; break;
    case CHICK_BG_SPRING_SAKURA: fname = "bg_spring_sakura.bin"; break;
    case CHICK_BG_AUTUMN_MAPLE:  fname = "bg_autumn_maple.bin"; break;
    case CHICK_BG_WINTER_SNOW:   fname = "bg_winter_snow.bin"; break;
    default: return false;
    }
    size_t len = 0;
    uint8_t *blob = chick_bg_read_host_asset(fname, &len);
    ok = decode_cbg1_into(bg, blob, len);
    free(blob);
#endif
    if (ok) {
        bg->loaded = id;
        if (bg->img) {
            lv_image_set_src(bg->img, &bg->dsc);
            lv_obj_invalidate(bg->img);
        }
    }
    return ok;
}

void chick_bg_release_pixels(chick_bg_t *bg)
{
    if (!bg) return;
    if (bg->img) {
        lv_image_set_src(bg->img, NULL);
        lv_obj_set_hidden(bg->img, true);
    }
    if (bg->pixels) {
        bg_free(bg->pixels);
        bg->pixels = NULL;
    }
    memset(&bg->dsc, 0, sizeof(bg->dsc));
    bg->loaded = CHICK_BG_NONE;
}

size_t chick_bg_resident_bytes(const chick_bg_t *bg)
{
    return (bg && bg->pixels) ? (size_t)410u * 502u * 2u : 0u;
}

void chick_bg_init(chick_bg_t *bg, lv_obj_t *parent,
                   bool (*cpu_acquire)(void), void (*cpu_release)(bool))
{
    memset(bg, 0, sizeof(*bg));
    bg->loaded = CHICK_BG_NONE;
    bg->active = CHICK_BG_NONE;
    bg->cpu_acquire = cpu_acquire;
    bg->cpu_release = cpu_release;

    /* Create the image slot only. Decode the active CBG1 later in apply()
     * so summer meadow boot does not keep a 412 KB night buffer resident. */
    bg->img = lv_image_create(parent);
    lv_obj_set_pos(bg->img, 0, 0);
    lv_obj_set_clickable(bg->img, false);
    lv_obj_set_hidden(bg->img, true);
}

void chick_bg_bind_foreground(chick_bg_t *bg,
                              lv_obj_t *const *clouds, unsigned cloud_count,
                              lv_obj_t *const *plants, unsigned plant_count,
                              void (*pause_meadow)(bool))
{
    bg->pause_meadow = pause_meadow;
    bg->cloud_count = cloud_count > 2 ? 2 : cloud_count;
    for (unsigned i = 0; i < bg->cloud_count; ++i) bg->clouds[i] = clouds[i];
    bg->plant_count = plant_count > 4 ? 4 : plant_count;
    for (unsigned i = 0; i < bg->plant_count; ++i) bg->plants[i] = plants[i];
}

chick_bg_id_t chick_bg_desired(bool night, chick_world_scene_t world, chick_season_t season)
{
    if (night) return CHICK_BG_COOP_NIGHT;
    if (world == CHICK_WORLD_COOP_DAY) return CHICK_BG_COOP_DAY;
    switch (season) {
    case CHICK_SEASON_SPRING: return CHICK_BG_SPRING_SAKURA;
    case CHICK_SEASON_AUTUMN: return CHICK_BG_AUTUMN_MAPLE;
    case CHICK_SEASON_WINTER: return CHICK_BG_WINTER_SNOW;
    default:                  return CHICK_BG_SUMMER_LAYERED;
    }
}

void chick_bg_apply(chick_bg_t *bg, chick_bg_id_t want, bool scene_paused, int ground_y)
{
    bool use_cbg = (want != CHICK_BG_SUMMER_LAYERED);
    if (use_cbg && bg->loaded != want) {
        if (!load_cbg1_slot(bg, want)) {
            ESP_LOGE(TAG, "background decode failed, falling back to summer meadow");
            want = CHICK_BG_SUMMER_LAYERED;
            use_cbg = false;
        }
    }
    if (!use_cbg) chick_bg_release_pixels(bg);
    bg->active = want;
    bool is_coop = (want == CHICK_BG_COOP_NIGHT || want == CHICK_BG_COOP_DAY);
    bool show_plants = (want == CHICK_BG_SUMMER_LAYERED);
    if (bg->img) lv_obj_set_hidden(bg->img, !use_cbg);
    if (bg->pause_meadow && WATCH_OPT_SCENE) bg->pause_meadow(is_coop || scene_paused);
    for (unsigned i = 0; i < bg->cloud_count; ++i) lv_obj_set_hidden(bg->clouds[i], is_coop);
    for (unsigned i = 0; i < bg->plant_count; ++i) lv_obj_set_hidden(bg->plants[i], !show_plants);
    const char *label = want == CHICK_BG_COOP_NIGHT ? "coop_sleep" :
                        want == CHICK_BG_COOP_DAY ? "coop_day" :
                        want == CHICK_BG_SPRING_SAKURA ? "spring_sakura" :
                        want == CHICK_BG_AUTUMN_MAPLE ? "autumn_maple" :
                        want == CHICK_BG_WINTER_SNOW ? "winter_snow" : "morning_meadow";
    ESP_LOGI(TAG, "background -> %s (ground_y=%d)", label, ground_y);
}

void chick_bg_set_meadow_paused(chick_bg_t *bg, bool paused)
{
    if (bg->pause_meadow && WATCH_OPT_SCENE) bg->pause_meadow(paused);
}
