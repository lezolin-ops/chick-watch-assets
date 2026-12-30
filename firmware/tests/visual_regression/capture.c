/* Headless LVGL visual regression capture for chick-watch v1.2.0.
 * Links the exact firmware runtime (chick_scene + pet + watch_home_clock + LVGL),
 * drives deterministic virtual time, checks rounded safe-area bounds & pixel
 * readability metrics, and writes raw 410x502 PPM frames + metrics.json. */
#include "lvgl.h"
#include "pet.h"
#include "watch_home_clock.h"
#include "watch_power.h"
#include "watch_audio.h"
#include "chick_vec/chick_scene.h"
#include "chick_vec/chick_weather.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define WATCH_W 410
#define WATCH_H 502
#define CORNER_R 111
#define SAFE_INSET 8
#define TICK_STEP_MS 33u

static int s_minute = 7 * 60 + 30;
static int s_weather = SKY_CLEAR;
static uint32_t s_pixels[WATCH_W * WATCH_H];

int chick_preview_minute(void) { return s_minute; }
int chick_preview_weather(void) { return s_weather; }
bool watch_settings_active(void) { return false; }

esp_err_t watch_power_client_create(const char *n, unsigned r, watch_power_client_t *p)
{
    (void)n; (void)r; *p = (void *)1; return 0;
}
esp_err_t watch_power_client_acquire(watch_power_client_t p) { (void)p; return 0; }
esp_err_t watch_power_client_release(watch_power_client_t p) { (void)p; return 0; }
bool watch_steps_get(uint32_t *s, bool *f) { *s = 8240; *f = false; return true; }
void watch_audio_play(chick_sfx_id_t id, uint8_t param, uint32_t seed) { (void)id; (void)param; (void)seed; }
void watch_audio_stop(void) {}
void watch_audio_set_night_quiet(bool quiet) { (void)quiet; }

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *p)
{
    const uint32_t *src = (const uint32_t *)p;
    int w = (int)(a->x2 - a->x1 + 1);
    for (int y = a->y1; y <= a->y2; ++y) {
        memcpy(&s_pixels[y * WATCH_W + a->x1], &src[(y - a->y1) * w], (size_t)w * sizeof(uint32_t));
    }
    lv_display_flush_ready(d);
}

static bool point_in_watch(int x, int y, int inset)
{
    if (x < inset || x > (WATCH_W - 1 - inset) || y < inset || y > (WATCH_H - 1 - inset)) {
        return false;
    }
    if ((x < CORNER_R || x > WATCH_W - CORNER_R) && (y < CORNER_R || y > WATCH_H - CORNER_R)) {
        int cx = (x < CORNER_R) ? CORNER_R : (WATCH_W - CORNER_R);
        int cy = (y < CORNER_R) ? CORNER_R : (WATCH_H - CORNER_R);
        int dx = x - cx;
        int dy = y - cy;
        int r = CORNER_R - inset;
        if (dx * dx + dy * dy > r * r) return false;
    }
    return true;
}

static bool rect_in_safe_area(const lv_area_t *a, int inset)
{
    return point_in_watch((int)a->x1, (int)a->y1, inset) &&
           point_in_watch((int)a->x2, (int)a->y1, inset) &&
           point_in_watch((int)a->x1, (int)a->y2, inset) &&
           point_in_watch((int)a->x2, (int)a->y2, inset);
}

static int check_labels_safe(lv_obj_t *root, int *checked_count)
{
    int violations = 0;
    if (!root || lv_obj_is_hidden(root)) return 0;
    if (lv_obj_check_type(root, &lv_label_class)) {
        const char *txt = lv_label_get_text(root);
        if (txt && txt[0] != '\0') {
            lv_area_t a;
            lv_obj_get_coords(root, &a);
            if (a.x2 > a.x1 && a.y2 > a.y1) {
                (*checked_count)++;
                /* Transformed labels (e.g. standby 2x scaled clock) report untransformed box. */
                int scale = lv_obj_get_style_transform_scale_x(root, 0);
                if (scale > 256) {
                    int cx = (int)(a.x1 + a.x2) / 2;
                    int cy = (int)(a.y1 + a.y2) / 2;
                    int hw = ((int)(a.x2 - a.x1) * scale) / 512;
                    int hh = ((int)(a.y2 - a.y1) * scale) / 512;
                    a.x1 = cx - hw; a.x2 = cx + hw;
                    a.y1 = cy - hh; a.y2 = cy + hh;
                }
                if (!rect_in_safe_area(&a, SAFE_INSET)) {
                    violations++;
                    fprintf(stderr, "[SAFE_AREA_VIOLATION] label=\"%s\" box=(%d,%d)-(%d,%d)\n",
                            txt, (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2);
                }
            }
        }
    }
    uint32_t count = lv_obj_get_child_count(root);
    for (uint32_t i = 0; i < count; ++i) {
        violations += check_labels_safe(lv_obj_get_child(root, i), checked_count);
    }
    return violations;
}

static void advance_ms(uint32_t total_ms)
{
    uint32_t elapsed = 0;
    while (elapsed < total_ms) {
        uint32_t step = (total_ms - elapsed) < TICK_STEP_MS ? (total_ms - elapsed) : TICK_STEP_MS;
        lv_tick_inc(step);
        lv_timer_handler();
        elapsed += step;
    }
}

static double srgb_to_linear(uint8_t c)
{
    double v = (double)c / 255.0;
    return (v <= 0.04045) ? (v / 12.92) : pow((v + 0.055) / 1.055, 2.4);
}

static double pixel_rel_luma(uint32_t px)
{
    uint8_t r = (uint8_t)((px >> 16) & 0xFFu);
    uint8_t g = (uint8_t)((px >> 8) & 0xFFu);
    uint8_t b = (uint8_t)(px & 0xFFu);
    return 0.2126 * srgb_to_linear(r) + 0.7152 * srgb_to_linear(g) + 0.0722 * srgb_to_linear(b);
}

static int cmp_double(const void *a, const void *b)
{
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da < db) ? -1 : (da > db) ? 1 : 0;
}

typedef struct {
    double bg_luma;
    double fg_luma;
    double contrast_ratio;
} region_contrast_t;

static region_contrast_t measure_region_contrast(int x1, int y1, int x2, int y2)
{
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 >= WATCH_W) x2 = WATCH_W - 1;
    if (y2 >= WATCH_H) y2 = WATCH_H - 1;
    int max_n = (x2 - x1 + 1) * (y2 - y1 + 1);
    double *vals = (double *)malloc((size_t)max_n * sizeof(double));
    int n = 0;
    for (int y = y1; y <= y2; ++y) {
        for (int x = x1; x <= x2; ++x) {
            if (!point_in_watch(x, y, 0)) continue;
            vals[n++] = pixel_rel_luma(s_pixels[y * WATCH_W + x]);
        }
    }
    region_contrast_t out = {0.0, 0.0, 1.0};
    if (n > 10) {
        qsort(vals, (size_t)n, sizeof(double), cmp_double);
        /* Lower quartile approximates local background; 97th percentile captures white glyph strokes. */
        double bg = vals[(int)(n * 0.25)];
        double fg = vals[(int)(n * 0.97)];
        if (fg < bg) { double tmp = fg; fg = bg; bg = tmp; }
        out.bg_luma = bg;
        out.fg_luma = fg;
        out.contrast_ratio = (fg + 0.05) / (bg + 0.05);
    }
    free(vals);
    return out;
}

typedef struct {
    double mean_luma;
    double std_luma;
    int chick_yellow_px;
} frame_stats_t;

static frame_stats_t measure_frame_stats(const chick_scene_diag_t *diag, bool is_pet_screen)
{
    double sum = 0.0, sum_sq = 0.0;
    int n = 0;
    int yellow = 0;
    int bx1 = is_pet_screen ? (diag->hit_x1 - 36) : 0;
    int by1 = is_pet_screen ? (diag->hit_y1 - 36) : 0;
    int bx2 = is_pet_screen ? (diag->hit_x2 + 36) : 0;
    int by2 = is_pet_screen ? (diag->hit_y2 + 36) : 0;

    for (int y = 0; y < WATCH_H; ++y) {
        for (int x = 0; x < WATCH_W; ++x) {
            if (!point_in_watch(x, y, 0)) continue;
            uint32_t px = s_pixels[y * WATCH_W + x];
            uint8_t r = (uint8_t)((px >> 16) & 0xFFu);
            uint8_t g = (uint8_t)((px >> 8) & 0xFFu);
            uint8_t b = (uint8_t)(px & 0xFFu);
            double l = 0.299 * r + 0.587 * g + 0.114 * b;
            sum += l;
            sum_sq += l * l;
            n++;
            if (is_pet_screen && x >= bx1 && x <= bx2 && y >= by1 && y <= by2) {
                /* Warm chick body yellow (tolerates dusk/moonlight tinting). */
                if ((int)r >= 95 && (int)g >= 75 && (int)r - (int)b >= 22 && (int)g - (int)b >= 12) {
                    yellow++;
                }
            }
        }
    }
    frame_stats_t out = {0.0, 0.0, yellow};
    if (n > 0) {
        out.mean_luma = sum / n;
        double var = (sum_sq / n) - (out.mean_luma * out.mean_luma);
        out.std_luma = var > 0.0 ? sqrt(var) : 0.0;
    }
    return out;
}

static bool write_ppm(const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    fprintf(fp, "P6\n%d %d\n255\n", WATCH_W, WATCH_H);
    uint8_t row[WATCH_W * 3];
    for (int y = 0; y < WATCH_H; ++y) {
        for (int x = 0; x < WATCH_W; ++x) {
            uint32_t px = s_pixels[y * WATCH_W + x];
            row[x * 3 + 0] = (uint8_t)((px >> 16) & 0xFFu);
            row[x * 3 + 1] = (uint8_t)((px >> 8) & 0xFFu);
            row[x * 3 + 2] = (uint8_t)(px & 0xFFu);
        }
        if (fwrite(row, 1, sizeof(row), fp) != sizeof(row)) {
            fclose(fp);
            return false;
        }
    }
    fclose(fp);
    return true;
}

static void sync_home_clock(int minute)
{
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_hour = minute / 60;
    t.tm_min = minute % 60;
    t.tm_mon = 9;
    t.tm_mday = 18;
    t.tm_wday = 0;
    watch_home_clock_update(&t, true);
}

static FILE *s_json = NULL;
static int s_captured = 0;

static void capture_scene(const char *out_dir, const char *id, const char *title,
                          lv_obj_t *screen, bool is_pet_screen,
                          int clock_x1, int clock_y1, int clock_x2, int clock_y2)
{
    lv_obj_update_layout(screen);
    lv_refr_now(NULL);

    char ppm_path[1024];
    snprintf(ppm_path, sizeof(ppm_path), "%s/raw/%s.ppm", out_dir, id);
    if (!write_ppm(ppm_path)) {
        fprintf(stderr, "Failed to write %s\n", ppm_path);
        exit(2);
    }

    int labels_checked = 0;
    int label_violations = check_labels_safe(screen, &labels_checked);

    chick_scene_diag_t diag;
    memset(&diag, 0, sizeof(diag));
    bool hit_in_watch = true;
    bool hit_center_safe = true;
    if (is_pet_screen) {
        chick_scene_get_diag(&diag);
        lv_area_t hb = {diag.hit_x1, diag.hit_y1, diag.hit_x2, diag.hit_y2};
        hit_in_watch = rect_in_safe_area(&hb, 0);
        hit_center_safe = point_in_watch((diag.hit_x1 + diag.hit_x2) / 2,
                                         (diag.hit_y1 + diag.hit_y2) / 2, SAFE_INSET);
    }

    region_contrast_t clk = measure_region_contrast(clock_x1, clock_y1, clock_x2, clock_y2);
    region_contrast_t pwr = is_pet_screen
        ? measure_region_contrast(110, 24, 300, 56)
        : measure_region_contrast(90, 245, 320, 295);
    frame_stats_t st = measure_frame_stats(&diag, is_pet_screen);

    if (s_captured > 0) fprintf(s_json, ",\n");
    fprintf(s_json,
        "    {\n"
        "      \"id\": \"%s\",\n"
        "      \"title\": \"%s\",\n"
        "      \"is_pet_screen\": %s,\n"
        "      \"minute\": %d,\n"
        "      \"weather\": %d,\n"
        "      \"ready\": %s,\n"
        "      \"night\": %s,\n"
        "      \"fsm_state\": %u,\n"
        "      \"sleep_phase\": %u,\n"
        "      \"catch_active\": %s,\n"
        "      \"catch_firefly\": %s,\n"
        "      \"pet_x\": %d,\n"
        "      \"ground_y\": %d,\n"
        "      \"hit_box\": [%d, %d, %d, %d],\n"
        "      \"hit_in_watch\": %s,\n"
        "      \"hit_center_safe\": %s,\n"
        "      \"pack_bytes\": %u,\n"
        "      \"labels_checked\": %d,\n"
        "      \"label_safe_violations\": %d,\n"
        "      \"clock_bg_luma\": %.4f,\n"
        "      \"clock_fg_luma\": %.4f,\n"
        "      \"clock_contrast_ratio\": %.3f,\n"
        "      \"power_contrast_ratio\": %.3f,\n"
        "      \"mean_luma\": %.2f,\n"
        "      \"std_luma\": %.2f,\n"
        "      \"chick_yellow_px\": %d\n"
        "    }",
        id, title, is_pet_screen ? "true" : "false",
        s_minute, s_weather,
        (!is_pet_screen || diag.ready) ? "true" : "false",
        diag.night ? "true" : "false",
        (unsigned)diag.fsm_state, (unsigned)diag.sleep_phase,
        diag.catch_active ? "true" : "false",
        diag.catch_firefly ? "true" : "false",
        (int)diag.pet_x, (int)diag.ground_y,
        (int)diag.hit_x1, (int)diag.hit_y1, (int)diag.hit_x2, (int)diag.hit_y2,
        hit_in_watch ? "true" : "false",
        hit_center_safe ? "true" : "false",
        (unsigned)diag.pack_bytes,
        labels_checked, label_violations,
        clk.bg_luma, clk.fg_luma, clk.contrast_ratio,
        pwr.contrast_ratio,
        st.mean_luma, st.std_luma, st.chick_yellow_px);
    s_captured++;
    printf("[CAPTURE] %-22s contrast=%.2f yellow=%-5d safe_viol=%d state=%u\n",
           id, clk.contrast_ratio, st.chick_yellow_px, label_violations, (unsigned)diag.fsm_state);
}

int main(int argc, char **argv)
{
    const char *out_dir = (argc > 1) ? argv[1] : "build/visual_regression";

    lv_init();
    lv_rand_set_seed(0xC41C2026u);

    lv_display_t *disp = lv_display_create(WATCH_W, WATCH_H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888);
    lv_draw_buf_t *draw_buf = lv_draw_buf_create(WATCH_W, WATCH_H, LV_COLOR_FORMAT_XRGB8888, LV_STRIDE_AUTO);
    if (!draw_buf) {
        fprintf(stderr, "Failed to allocate LVGL draw buffer\n");
        return 1;
    }
    lv_display_set_draw_buffers(disp, draw_buf, NULL);
    lv_display_set_render_mode(disp, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(disp, flush_cb);

    lv_obj_t *home = lv_screen_active();
    s_minute = 7 * 60 + 30;
    s_weather = SKY_CLEAR;
    pet_create(home, WATCH_W, WATCH_H);
    if (!chick_scene_ready()) {
        fprintf(stderr, "chick_scene_ready() returned false\n");
        return 2;
    }
    watch_home_clock_create(home);
    watch_status_set_power(LV_SYMBOL_BATTERY_3 "  75%");
    sync_home_clock(s_minute);

    char json_path[1024];
    snprintf(json_path, sizeof(json_path), "%s/metrics.json", out_dir);
    s_json = fopen(json_path, "wb");
    if (!s_json) {
        fprintf(stderr, "Failed to open %s\n", json_path);
        return 1;
    }
    fprintf(s_json, "{\n  \"width\": %d,\n  \"height\": %d,\n  \"corner_r\": %d,\n  \"safe_inset\": %d,\n  \"scenes\": [\n",
            WATCH_W, WATCH_H, CORNER_R, SAFE_INSET);

    /* 1. Morning meadow (07:30 clear) */
    advance_ms(330);
    capture_scene(out_dir, "01_morning_meadow", "晨光晴天草地 (07:30)", home, true, 75, 58, 335, 134);

    /* 2. Noon meadow (12:30 clear - brightest sky vignette check) */
    s_minute = 12 * 60 + 30; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(400);
    capture_scene(out_dir, "02_noon_meadow", "正午强光草地 (12:30)", home, true, 75, 58, 335, 134);

    /* 3. Sunset meadow (18:15 clear) */
    s_minute = 18 * 60 + 15; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(500);
    capture_scene(out_dir, "03_sunset_meadow", "黄昏晚霞草地 (18:15)", home, true, 75, 58, 335, 134);

    /* 4. Moonlight meadow (20:30 clear - background fireflies & dimmed flowers) */
    s_minute = 20 * 60 + 30; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(600);
    capture_scene(out_dir, "04_moonlight_meadow", "月夜草地与萤火虫 (20:30)", home, true, 75, 58, 335, 134);

    /* 5. Rain shelter under mushroom (14:30 rain) */
    s_minute = 14 * 60 + 30; s_weather = SKY_RAIN; sync_home_clock(s_minute);
    advance_ms(7000);
    capture_scene(out_dir, "05_rain_shelter", "阵雨蘑菇避雨 (14:30)", home, true, 75, 58, 335, 134);

    /* 6. After-rain puddle play (15:00 after rain) */
    s_minute = 15 * 60 + 0; s_weather = SKY_AFTER; sync_home_clock(s_minute);
    advance_ms(4500);
    capture_scene(out_dir, "06_after_rain_puddle", "雨后水洼踩水 (15:00)", home, true, 75, 58, 335, 134);

    /* 7. Peck forage (09:00 clear) */
    s_minute = 9 * 60 + 0; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(1200);
    chick_scene_preview_peck();
    advance_ms(528);
    capture_scene(out_dir, "07_peck_forage", "侧身啄地觅食 (09:00)", home, true, 75, 58, 335, 134);

    /* 8. 45-degree preen (10:00 clear) */
    s_minute = 10 * 60 + 0; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(1800);
    chick_scene_preview_activity(3);
    advance_ms(1100);
    capture_scene(out_dir, "08_preen_45deg", "45度双眼头梳羽 (10:00)", home, true, 75, 58, 335, 134);

    /* 9. Doze alert (13:30 clear) */
    s_minute = 13 * 60 + 30; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(1200);
    chick_scene_preview_activity(4);
    advance_ms(1200);
    capture_scene(out_dir, "09_doze_alert", "侧身打盹 (13:30)", home, true, 75, 58, 335, 134);

    /* 10. Daytime butterfly catch mini-game (11:00 clear) */
    s_minute = 11 * 60 + 0; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    chick_scene_force_wake();
    advance_ms(2200);
    chick_scene_preview_catch();
    advance_ms(990);
    capture_scene(out_dir, "10_catch_butterfly", "白天抓蝴蝶微游戏 (11:00)", home, true, 75, 58, 335, 134);

    /* 11. Night/moonlight firefly catch mini-game (20:45 clear) */
    s_minute = 20 * 60 + 45; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(600);
    chick_scene_preview_catch();
    advance_ms(990);
    capture_scene(out_dir, "11_night_catch_firefly", "月夜拍萤火虫微游戏 (20:45)", home, true, 75, 58, 335, 134);

    /* 12. Night coop sleep (23:30 - allow 520ms*2 veil fade + nest settle) */
    s_minute = 23 * 60 + 30; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(6500);
    capture_scene(out_dir, "12_night_coop_sleep", "夜间鸡舍安睡 (23:30)", home, true, 75, 58, 335, 134);

    /* 13. Low-power black standby clock face (08:30) */
    pet_set_paused(true);
    lv_obj_t *standby = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(standby, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(standby, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(standby, false);
    watch_standby_face_create(standby);
    struct tm st_tm;
    memset(&st_tm, 0, sizeof(st_tm));
    st_tm.tm_hour = 8; st_tm.tm_min = 30; st_tm.tm_mon = 9; st_tm.tm_mday = 18; st_tm.tm_wday = 0;
    s_minute = 8 * 60 + 30; s_weather = SKY_CLEAR;
    watch_standby_face_update(&st_tm, true);
    lv_screen_load(standby);
    capture_scene(out_dir, "13_standby_face", "待机纯黑表盘 (08:30)", standby, false, 70, 150, 340, 240);

    /* Switch back to home screen for PU-123 Day Coop & seasonal backgrounds. */
    lv_screen_load(home);
    pet_set_paused(false);
    s_minute = 10 * 60 + 30; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(1200);

    /* 14. Day Coop feeding scene (10:30 clear) */
    chick_scene_preview_toggle_coop();
    advance_ms(400);
    capture_scene(out_dir, "14_day_coop_feed", "日间鸡舍食盆喂食 (10:30)", home, true, 75, 58, 335, 134);
    chick_scene_preview_toggle_coop();
    advance_ms(300);

    /* 15. Spring sakura meadow (09:30 clear; cycle Summer -> Autumn -> Winter -> Spring) */
    chick_scene_preview_cycle_season(); /* Autumn */
    s_minute = 16 * 60 + 0; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(400);
    capture_scene(out_dir, "15_autumn_maple", "秋季枫叶草地 (16:00)", home, true, 75, 58, 335, 134);

    /* 16. Winter snow meadow (11:30 clear - white sky/snow clock contrast check) */
    chick_scene_preview_cycle_season(); /* Winter */
    s_minute = 11 * 60 + 30; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(400);
    capture_scene(out_dir, "16_winter_snow", "冬季雪景草地 (11:30)", home, true, 75, 58, 335, 134);

    /* 17. Spring sakura meadow (09:30 clear) */
    chick_scene_preview_cycle_season(); /* Spring */
    s_minute = 9 * 60 + 30; s_weather = SKY_CLEAR; sync_home_clock(s_minute);
    advance_ms(400);
    capture_scene(out_dir, "17_spring_sakura", "春季樱花草地 (09:30)", home, true, 75, 58, 335, 134);

    fprintf(s_json, "\n  ]\n}\n");
    fclose(s_json);
    printf("Captured %d deterministic visual regression scenes into %s\n", s_captured, out_dir);
    return 0;
}
