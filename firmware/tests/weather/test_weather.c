#include "watch_weather_core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_presets_and_urls(void)
{
    unsigned n = watch_weather_preset_count();
    assert(n >= 20);
    for (unsigned i = 0; i < n; ++i) {
        const watch_weather_city_t *c = watch_weather_preset_at(i);
        assert(c != NULL);
        assert(watch_weather_city_valid(c));
        char url[320];
        assert(watch_weather_build_forecast_url(c, url, sizeof(url)));
        assert(strstr(url, "https://api.open-meteo.com/v1/forecast?latitude=") == url);
        assert(strstr(url, "forecast_days=3") != NULL);
    }
    assert(watch_weather_preset_at(n) == NULL);

    /* Negative coordinates (Sydney / New York) */
    watch_weather_city_t sydney = { "Sydney", "NSW, AU", -338688, 1512093 };
    char url[320];
    assert(watch_weather_build_forecast_url(&sydney, url, sizeof(url)));
    assert(strstr(url, "latitude=-33.8688&longitude=151.2093") != NULL);

    /* Invalid coordinates rejected */
    watch_weather_city_t bad = { "Bad", "", 950000, 0 };
    assert(!watch_weather_city_valid(&bad));
    assert(!watch_weather_build_forecast_url(&bad, url, sizeof(url)));

    /* Geocode URL percent-encoding */
    assert(watch_weather_build_geocode_url("  New York  ", url, sizeof(url)));
    assert(strstr(url, "name=New%20York&count=5&language=en&format=json") != NULL);
    assert(!watch_weather_build_geocode_url("a", url, sizeof(url)));
    assert(!watch_weather_build_geocode_url("   ", url, sizeof(url)));
    assert(!watch_weather_build_geocode_url("Shanghai", url, 40));
}

static void test_forecast_valid_and_atomic_errors(void)
{
    /* Exact live Open-Meteo payload for Shanghai */
    const char *live =
        "{\"latitude\":31.247803,\"longitude\":121.5,\"generationtime_ms\":0.5065,"
        "\"utc_offset_seconds\":28800,\"timezone\":\"Asia/Shanghai\",\"elevation\":5.0,"
        "\"current_units\":{\"time\":\"iso8601\",\"temperature_2m\":\"°C\"},"
        "\"current\":{\"time\":\"2026-12-27T08:30\",\"interval\":900,"
        "\"temperature_2m\":-1.7,\"relative_humidity_2m\":55,\"weather_code\":0,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\",\"2026-12-28\",\"2026-12-29\"],"
        "\"weather_code\":[0,61,95],\"temperature_2m_max\":[3.9,9.4,10.7],"
        "\"temperature_2m_min\":[-4.1,-1.6,0.0]}}";

    watch_weather_data_t data;
    memset(&data, 0xAA, sizeof(data));
    assert(watch_weather_parse_forecast(live, strlen(live), &data));
    assert(data.temp_c10 == -17);
    assert(data.humidity == 55);
    assert(data.wmo_code == 0);
    assert(data.is_day == 1);
    assert(strcmp(data.observed_at, "2026-12-27T08:30") == 0);
    assert(data.day_count == 3);
    assert(strcmp(data.days[0].date, "2026-12-27") == 0);
    assert(data.days[0].temp_min_c10 == -41 && data.days[0].temp_max_c10 == 39);
    assert(data.days[1].wmo_code == 61 && data.days[2].wmo_code == 95);

    /* Formatting checks */
    char buf[32];
    watch_weather_format_temp_whole(-17, buf, sizeof(buf));
    assert(strcmp(buf, "-2°C") == 0);
    watch_weather_format_temp_whole(244, buf, sizeof(buf));
    assert(strcmp(buf, "24°C") == 0);
    watch_weather_format_temp_one(-17, buf, sizeof(buf));
    assert(strcmp(buf, "-1.7°C") == 0);
    watch_weather_format_range(-41, 39, buf, sizeof(buf));
    assert(strcmp(buf, "-4~4°C") == 0);

    /* Atomic cache preservation on every malformed / missing-field / out-of-range payload */
    watch_weather_data_t saved = data;
    const char *bad_payloads[] = {
        /* Missing temperature_2m (must NOT silently default to 0°C) */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"relative_humidity_2m\":55,\"weather_code\":0,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[5],\"temperature_2m_min\":[1]}}",
        /* Null weather_code */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":12.0,\"relative_humidity_2m\":55,\"weather_code\":null,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[5],\"temperature_2m_min\":[1]}}",
        /* Float weather_code */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":12.0,\"relative_humidity_2m\":55,\"weather_code\":61.5,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[5],\"temperature_2m_min\":[1]}}",
        /* Out-of-range temperature */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":99.0,\"relative_humidity_2m\":55,\"weather_code\":0,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[5],\"temperature_2m_min\":[1]}}",
        /* Out-of-range humidity */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":12.0,\"relative_humidity_2m\":101,\"weather_code\":0,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[5],\"temperature_2m_min\":[1]}}",
        /* Invalid is_day */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":12.0,\"relative_humidity_2m\":50,\"weather_code\":0,\"is_day\":2},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[5],\"temperature_2m_min\":[1]}}",
        /* Invalid ISO time */
        "{\"current\":{\"time\":\"2026-13-27T25:00\",\"temperature_2m\":12.0,\"relative_humidity_2m\":50,\"weather_code\":0,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[5],\"temperature_2m_min\":[1]}}",
        /* Daily min > max */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":12.0,\"relative_humidity_2m\":50,\"weather_code\":0,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[2.0],\"temperature_2m_min\":[5.0]}}",
        /* Mismatched daily array lengths */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":12.0,\"relative_humidity_2m\":50,\"weather_code\":0,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\",\"2026-12-28\"],\"weather_code\":[0],\"temperature_2m_max\":[5,6],\"temperature_2m_min\":[1,2]}}",
        /* Truncated JSON */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":12.0",
        /* Trailing garbage */
        "{\"current\":{\"time\":\"2026-12-27T08:30\",\"temperature_2m\":12.0,\"relative_humidity_2m\":50,\"weather_code\":0,\"is_day\":1},"
        "\"daily\":{\"time\":[\"2026-12-27\"],\"weather_code\":[0],\"temperature_2m_max\":[5],\"temperature_2m_min\":[1]}} trailing",
    };
    for (unsigned i = 0; i < sizeof(bad_payloads) / sizeof(bad_payloads[0]); ++i) {
        assert(!watch_weather_parse_forecast(bad_payloads[i], strlen(bad_payloads[i]), &data));
        assert(memcmp(&data, &saved, sizeof(data)) == 0);
    }
}

static void test_geocode_parser(void)
{
    const char *suzhou =
        "{\"results\":["
        "{\"id\":1793743,\"name\":\"Suzhou\",\"latitude\":33.63611,\"longitude\":116.97889,"
        "\"country_code\":\"CN\",\"admin1\":\"Anhui\",\"country\":\"China\"},"
        "{\"id\":1886760,\"name\":\"Suzhou\",\"latitude\":31.30408,\"longitude\":120.59538,"
        "\"country_code\":\"CN\",\"admin1\":\"Jiangsu\",\"country\":\"China\"},"
        "{\"id\":1,\"name\":\"Singapore\",\"latitude\":1.2897,\"longitude\":103.8501,"
        "\"country_code\":\"SG\",\"admin1\":null,\"country\":\"Singapore\"}"
        "],\"generationtime_ms\":0.13}";

    watch_weather_city_t out[5];
    unsigned count = 99;
    assert(watch_weather_parse_geocode(suzhou, strlen(suzhou), out, 5, &count));
    assert(count == 3);
    assert(strcmp(out[0].name, "Suzhou") == 0 && strcmp(out[0].region, "Anhui, CN") == 0);
    assert(strcmp(out[1].name, "Suzhou") == 0 && strcmp(out[1].region, "Jiangsu, CN") == 0);
    assert(out[1].lat_e4 == 313041 && out[1].lon_e4 == 1205954);
    assert(strcmp(out[2].name, "Singapore") == 0 && strcmp(out[2].region, "Singapore") == 0);

    /* No results (Open-Meteo omits "results" when nothing matches) */
    const char *empty1 = "{\"generationtime_ms\":0.1}";
    assert(watch_weather_parse_geocode(empty1, strlen(empty1), out, 5, &count));
    assert(count == 0);

    const char *empty2 = "{\"results\":null}";
    assert(watch_weather_parse_geocode(empty2, strlen(empty2), out, 5, &count));
    assert(count == 0);

    /* Malformed JSON rejected */
    assert(!watch_weather_parse_geocode("{broken", 7, out, 5, &count));
}

static void test_wmo_and_policy(void)
{
    assert(watch_weather_wmo_to_sky(0) == SKY_CLEAR);
    assert(watch_weather_wmo_to_sky(1) == SKY_CLEAR);
    assert(watch_weather_wmo_to_sky(2) == SKY_CLOUD);
    assert(watch_weather_wmo_to_sky(3) == SKY_CLOUD);
    assert(watch_weather_wmo_to_sky(45) == SKY_CLOUD);
    assert(watch_weather_wmo_to_sky(61) == SKY_RAIN);
    assert(watch_weather_wmo_to_sky(80) == SKY_RAIN);
    assert(watch_weather_wmo_to_sky(95) == SKY_RAIN);
    assert(strcmp(watch_weather_wmo_label(0), "晴") == 0);
    assert(strcmp(watch_weather_wmo_label(61), "小雨") == 0);
    assert(strcmp(watch_weather_wmo_label(95), "雷阵雨") == 0);
    assert(strcmp(watch_weather_wmo_label(999), "未知") == 0);

    watch_weather_policy_t p;
    watch_weather_policy_init(&p);
    int64_t t = 1000LL * 1000000LL;
    chick_weather_t sky = SKY_CLEAR;

    /* Before first fetch: stale, auto-due, scene falls back */
    assert(watch_weather_policy_is_stale(&p, t));
    assert(watch_weather_policy_auto_due(&p, t));
    assert(!watch_weather_policy_scene_sky(&p, false, 0, t, &sky));

    /* Backoff progression: 120s -> 300s -> 900s -> 1800s */
    assert(watch_weather_policy_on_failure(&p, t) == 120u);
    assert(!watch_weather_policy_auto_due(&p, t + 119LL * 1000000LL));
    assert(watch_weather_policy_auto_due(&p, t + 120LL * 1000000LL));
    t += 120LL * 1000000LL;
    assert(watch_weather_policy_on_failure(&p, t) == 300u);
    t += 300LL * 1000000LL;
    assert(watch_weather_policy_on_failure(&p, t) == 900u);
    t += 900LL * 1000000LL;
    assert(watch_weather_policy_on_failure(&p, t) == 1800u);

    /* Rain fetched -> SKY_RAIN, backoff resets */
    watch_weather_policy_on_success(&p, 61, t);
    assert(!watch_weather_policy_is_stale(&p, t));
    assert(!watch_weather_policy_auto_due(&p, t + 10LL * 60 * 1000000LL));
    assert(watch_weather_policy_auto_due(&p, t + WATCH_WEATHER_REFRESH_US));
    assert(watch_weather_policy_scene_sky(&p, true, 61, t + 60LL * 1000000LL, &sky) && sky == SKY_RAIN);

    /* 20 minutes later rain clears -> SKY_AFTER puddle window! */
    t += 20LL * 60 * 1000000LL;
    watch_weather_policy_on_success(&p, 0, t);
    assert(watch_weather_policy_scene_sky(&p, true, 0, t + 10LL * 60 * 1000000LL, &sky) && sky == SKY_AFTER);

    /* After 35 minutes since last rain -> SKY_CLEAR */
    assert(watch_weather_policy_scene_sky(&p, true, 0, t + 20LL * 60 * 1000000LL, &sky) && sky == SKY_CLEAR);

    /* After 3 hours without refresh -> stale, scene falls back cleanly */
    assert(watch_weather_policy_is_stale(&p, t + WATCH_WEATHER_STALE_US));
    assert(!watch_weather_policy_scene_sky(&p, true, 0, t + WATCH_WEATHER_STALE_US, &sky));

    /* City change resets rain memory and triggers immediate refresh */
    watch_weather_policy_on_city_changed(&p);
    assert(watch_weather_policy_auto_due(&p, t));
    assert(!watch_weather_policy_scene_sky(&p, false, 0, t, &sky));
}

int main(void)
{
    test_presets_and_urls();
    test_forecast_valid_and_atomic_errors();
    test_geocode_parser();
    test_wmo_and_policy();
    puts("PASS: weather core (presets, URL encoding, strict Open-Meteo forecast & geocode parsers, atomic error retention, WMO mapping, backoff/stale/after-rain policy)");
    return 0;
}
