#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "chick_vec/chick_weather.h"

#define WATCH_WEATHER_MAX_DAYS 3u
#define WATCH_WEATHER_MAX_SEARCH 5u
#define WATCH_WEATHER_NAME_CAP 48u
#define WATCH_WEATHER_REGION_CAP 48u
#define WATCH_WEATHER_MSG_CAP 64u

#define WATCH_WEATHER_REFRESH_US     (30LL * 60 * 1000000)
#define WATCH_WEATHER_STALE_US       (3LL * 3600 * 1000000)
#define WATCH_WEATHER_AFTER_RAIN_US  (35LL * 60 * 1000000)
#define WATCH_WEATHER_MAX_AUTO_RETRY 3u

typedef struct {
    char name[WATCH_WEATHER_NAME_CAP];
    char region[WATCH_WEATHER_REGION_CAP];
    int32_t lat_e4; /* latitude * 10000, range [-900000, 900000] */
    int32_t lon_e4; /* longitude * 10000, range [-1800000, 1800000] */
} watch_weather_city_t;

typedef struct {
    char date[12];       /* "YYYY-MM-DD" */
    int16_t temp_min_c10; /* tenths of deg C */
    int16_t temp_max_c10; /* tenths of deg C */
    int16_t wmo_code;     /* 0..99 */
} watch_weather_day_t;

typedef struct {
    int16_t temp_c10;     /* tenths of deg C */
    uint8_t humidity;     /* 0..100 */
    uint8_t is_day;       /* 0 or 1 */
    int16_t wmo_code;     /* 0..99 */
    char observed_at[20]; /* "YYYY-MM-DDTHH:MM" */
    uint8_t day_count;    /* 1..WATCH_WEATHER_MAX_DAYS */
    watch_weather_day_t days[WATCH_WEATHER_MAX_DAYS];
} watch_weather_data_t;

typedef enum {
    WATCH_WEATHER_IDLE = 0,
    WATCH_WEATHER_UPDATING,
    WATCH_WEATHER_OK,
    WATCH_WEATHER_FAILED,
} watch_weather_state_t;

typedef enum {
    WATCH_SEARCH_IDLE = 0,
    WATCH_SEARCH_BUSY,
    WATCH_SEARCH_OK,
    WATCH_SEARCH_EMPTY,
    WATCH_SEARCH_FAILED,
} watch_weather_search_state_t;

typedef struct {
    watch_weather_state_t state;
    bool has_data;
    bool stale;
    bool city_save_failed;
    watch_weather_city_t city;
    watch_weather_data_t data;
    int64_t updated_mono_us;
    int64_t updated_epoch; /* 0 if wall clock was invalid when fetched */
    char message[WATCH_WEATHER_MSG_CAP];
    uint32_t revision;

    watch_weather_search_state_t search_state;
    char search_query[36];
    char search_message[WATCH_WEATHER_MSG_CAP];
    unsigned search_count;
    watch_weather_city_t search_results[WATCH_WEATHER_MAX_SEARCH];
    uint32_t search_revision;
} watch_weather_snapshot_t;

/* Monotonic retry / refresh policy (immune to SNTP clock jumps). */
typedef struct {
    unsigned fail_stage;
    int64_t next_retry_us;
    int64_t last_ok_us;
    int64_t last_rain_us; /* -1 if no recent rain */
    bool has_ok;
} watch_weather_policy_t;

void watch_weather_policy_init(watch_weather_policy_t *p);
void watch_weather_policy_on_success(watch_weather_policy_t *p, int16_t wmo_code, int64_t now_us);
unsigned watch_weather_policy_on_failure(watch_weather_policy_t *p, int64_t now_us);
void watch_weather_policy_on_city_changed(watch_weather_policy_t *p);
bool watch_weather_policy_is_stale(const watch_weather_policy_t *p, int64_t now_us);
bool watch_weather_policy_auto_due(const watch_weather_policy_t *p, int64_t now_us);

/* Map fresh real weather to the chick grassland sky; returns false to fall back to local sim. */
bool watch_weather_policy_scene_sky(const watch_weather_policy_t *p, bool has_data,
                                    int16_t wmo_code, int64_t now_us, chick_weather_t *out);

/* Curated Chinese preset cities (all glyphs included in watch_font_24.c). */
unsigned watch_weather_preset_count(void);
const watch_weather_city_t *watch_weather_preset_at(unsigned index);
bool watch_weather_city_valid(const watch_weather_city_t *city);

/* WMO weather code helpers. */
const char *watch_weather_wmo_label(int16_t wmo_code);
chick_weather_t watch_weather_wmo_to_sky(int16_t wmo_code);

/* Formatting helpers (integer tenths -> rounded °C string, e.g. "-2°C", "24°C"). */
void watch_weather_format_temp_whole(int16_t c10, char *buf, size_t cap);
void watch_weather_format_temp_one(int16_t c10, char *buf, size_t cap);
void watch_weather_format_range(int16_t min_c10, int16_t max_c10, char *buf, size_t cap);

/* URL builders (percent-encodes query safely; returns false if buffer too small or invalid). */
bool watch_weather_build_forecast_url(const watch_weather_city_t *city, char *buf, size_t cap);
bool watch_weather_build_geocode_url(const char *query, char *buf, size_t cap);

/* Strict, zero-allocation Open-Meteo JSON parsers.
 * Atomic: never modifies *out on parse/validation failure. */
bool watch_weather_parse_forecast(const char *json, size_t len, watch_weather_data_t *out);
bool watch_weather_parse_geocode(const char *json, size_t len,
                                 watch_weather_city_t *out, unsigned max_out, unsigned *out_count);
