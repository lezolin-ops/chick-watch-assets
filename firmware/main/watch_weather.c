/* Background Open-Meteo weather & geocoding worker.
 * Never calls LVGL; coordinates Wi-Fi via watch_wifi_status() and protects
 * active HTTP requests with a bounded WATCH_POWER_NETWORK lease. */
#include "watch_weather.h"
#include "watch_wifi.h"
#include "watch_power.h"
#include "watch_clock.h"
#include "esp_attr.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define WATCH_WEATHER_HTTP_MAX_BYTES 16384u
#define WATCH_WEATHER_HTTP_TIMEOUT_MS 15000

static const char *TAG = "watch_weather";

typedef enum {
    CMD_REFRESH_AUTO = 0,
    CMD_REFRESH_MANUAL,
    CMD_SEARCH,
} weather_cmd_kind_t;

typedef struct {
    weather_cmd_kind_t kind;
    char query[36];
} weather_cmd_t;

typedef struct {
    char *data;
    size_t len;
    size_t cap;
    bool overflow;
} http_buf_t;

static SemaphoreHandle_t s_lock;
static QueueHandle_t s_queue;
static watch_weather_snapshot_t s_snap;
static watch_weather_policy_t s_policy;
static atomic_bool s_blanked;
/* Single-worker Wi-Fi snapshot in PSRAM BSS avoids ~3.4 KB of stack usage during TLS. */
static EXT_RAM_BSS_ATTR watch_wifi_status_t s_wst;

static void *weather_alloc(size_t n)
{
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : malloc(n);
}

static void weather_free(void *p)
{
    heap_caps_free(p);
}

static esp_err_t http_event_cb(esp_http_client_event_t *evt)
{
    if (evt->event_id != HTTP_EVENT_ON_DATA || !evt->user_data) return ESP_OK;
    http_buf_t *buf = (http_buf_t *)evt->user_data;
    if (evt->data_len <= 0) return ESP_OK;
    size_t add = (size_t)evt->data_len;
    if (buf->overflow || buf->len + add >= buf->cap) {
        buf->overflow = true;
        return ESP_FAIL;
    }
    memcpy(buf->data + buf->len, evt->data, add);
    buf->len += add;
    buf->data[buf->len] = '\0';
    return ESP_OK;
}

typedef enum {
    FETCH_OK = 0,
    FETCH_NO_WIFI,
    FETCH_NO_IP,
    FETCH_NO_LEASE,
    FETCH_NO_MEM,
    FETCH_HTTP_ERR,
    FETCH_HTTP_STATUS,
    FETCH_OVERFLOW,
} fetch_err_t;

static fetch_err_t http_fetch_json(const char *url, watch_power_client_t *net_client,
                                   char **out_body, size_t *out_len)
{
    *out_body = NULL;
    *out_len = 0;

    watch_wifi_status(&s_wst);
    if (!s_wst.enabled) return FETCH_NO_WIFI;
    if (!s_wst.ip[0]) return FETCH_NO_IP;

    if (!*net_client && WATCH_POWER_ENABLED) {
        watch_power_client_create("weather", WATCH_POWER_NETWORK, net_client);
    }
    bool held = *net_client && watch_power_client_acquire(*net_client) == ESP_OK;
    if (*net_client && !held) return FETCH_NO_LEASE;

    char *raw = (char *)weather_alloc(WATCH_WEATHER_HTTP_MAX_BYTES + 1u);
    if (!raw) {
        if (held) watch_power_client_release(*net_client);
        return FETCH_NO_MEM;
    }
    raw[0] = '\0';
    http_buf_t hb = { .data = raw, .len = 0, .cap = WATCH_WEATHER_HTTP_MAX_BYTES + 1u, .overflow = false };

    esp_http_client_config_t cfg = {
        .url = url,
        .method = HTTP_METHOD_GET,
        .timeout_ms = WATCH_WEATHER_HTTP_TIMEOUT_MS,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .event_handler = http_event_cb,
        .user_data = &hb,
        .buffer_size = 2048,
        .buffer_size_tx = 1024,
        .max_redirection_count = 2,
    };

    fetch_err_t result = FETCH_HTTP_ERR;
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (client) {
        esp_err_t err = esp_http_client_perform(client);
        if (hb.overflow) {
            result = FETCH_OVERFLOW;
        } else if (err != ESP_OK) {
            ESP_LOGW(TAG, "HTTP request failed: %s", esp_err_to_name(err));
            result = FETCH_HTTP_ERR;
        } else {
            int status = esp_http_client_get_status_code(client);
            if (status != 200) {
                ESP_LOGW(TAG, "HTTP status %d", status);
                result = FETCH_HTTP_STATUS;
            } else {
                result = FETCH_OK;
            }
        }
        esp_http_client_cleanup(client);
    }

    if (held) watch_power_client_release(*net_client);

    if (result != FETCH_OK) {
        weather_free(raw);
        return result;
    }
    *out_body = raw;
    *out_len = hb.len;
    return FETCH_OK;
}

static const char *fetch_err_message(fetch_err_t err, bool has_cache)
{
    switch (err) {
    case FETCH_NO_WIFI: return "Wi-Fi 已关闭";
    case FETCH_NO_IP:   return "未连接网络";
    case FETCH_NO_LEASE:return "网络正在停止，请重试";
    case FETCH_OVERFLOW:return "天气数据异常，请重试";
    case FETCH_HTTP_STATUS:
    case FETCH_HTTP_ERR:
    default:
        return has_cache ? "更新失败，显示旧数据" : "获取失败，请检查网络";
    }
}

static void do_refresh(bool manual, watch_power_client_t *net_client)
{
    watch_weather_city_t city;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    city = s_snap.city;
    s_snap.state = WATCH_WEATHER_UPDATING;
    snprintf(s_snap.message, sizeof(s_snap.message), "正在更新天气…");
    s_snap.revision++;
    xSemaphoreGive(s_lock);

    char url[320];
    if (!watch_weather_build_forecast_url(&city, url, sizeof(url))) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_snap.state = WATCH_WEATHER_FAILED;
        snprintf(s_snap.message, sizeof(s_snap.message), "城市坐标无效");
        s_snap.revision++;
        xSemaphoreGive(s_lock);
        return;
    }

    char *body = NULL;
    size_t body_len = 0;
    fetch_err_t ferr = http_fetch_json(url, net_client, &body, &body_len);
    int64_t now_us = esp_timer_get_time();

    if (ferr != FETCH_OK) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        bool same_city = (s_snap.city.lat_e4 == city.lat_e4 && s_snap.city.lon_e4 == city.lon_e4 &&
                          strcmp(s_snap.city.name, city.name) == 0);
        if (same_city) {
            /* Do not advance backoff when radio is intentionally off or disconnected. */
            if (ferr != FETCH_NO_WIFI && ferr != FETCH_NO_IP) {
                unsigned delay_s = watch_weather_policy_on_failure(&s_policy, now_us);
                if (!manual) {
                    ESP_LOGI(TAG, "Weather retry backoff: next in %us (stage=%u)", delay_s, s_policy.fail_stage);
                }
            }
            s_snap.state = WATCH_WEATHER_FAILED;
            s_snap.stale = watch_weather_policy_is_stale(&s_policy, now_us);
            snprintf(s_snap.message, sizeof(s_snap.message), "%s", fetch_err_message(ferr, s_snap.has_data));
            s_snap.revision++;
        }
        xSemaphoreGive(s_lock);
        return;
    }

    watch_weather_data_t parsed;
    bool ok = watch_weather_parse_forecast(body, body_len, &parsed);
    weather_free(body);

    xSemaphoreTake(s_lock, portMAX_DELAY);
    /* Ignore stale result if the user switched cities while HTTP was in flight. */
    bool same_city = (s_snap.city.lat_e4 == city.lat_e4 && s_snap.city.lon_e4 == city.lon_e4 &&
                      strcmp(s_snap.city.name, city.name) == 0);
    if (!same_city) {
        xSemaphoreGive(s_lock);
        return;
    }
    if (!ok) {
        watch_weather_policy_on_failure(&s_policy, now_us);
        s_snap.state = WATCH_WEATHER_FAILED;
        s_snap.stale = watch_weather_policy_is_stale(&s_policy, now_us);
        snprintf(s_snap.message, sizeof(s_snap.message), "%s",
                 s_snap.has_data ? "数据校验失败，保留旧数据" : "天气数据异常，请重试");
        s_snap.revision++;
        ESP_LOGW(TAG, "Open-Meteo forecast validation failed");
    } else {
        s_snap.data = parsed;
        s_snap.has_data = true;
        s_snap.stale = false;
        s_snap.state = WATCH_WEATHER_OK;
        s_snap.updated_mono_us = now_us;
        s_snap.updated_epoch = watch_clock_time_valid() ? (int64_t)time(NULL) : 0;
        snprintf(s_snap.message, sizeof(s_snap.message), "已更新");
        watch_weather_policy_on_success(&s_policy, parsed.wmo_code, now_us);
        s_snap.revision++;
        ESP_LOGI(TAG, "Weather updated (%s): %.1fC, RH=%u%%, WMO=%d",
                 city.name, parsed.temp_c10 / 10.0f, (unsigned)parsed.humidity, (int)parsed.wmo_code);
    }
    xSemaphoreGive(s_lock);
}

static void do_search(const char *query, watch_power_client_t *net_client)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_snap.search_state = WATCH_SEARCH_BUSY;
    s_snap.search_count = 0;
    snprintf(s_snap.search_query, sizeof(s_snap.search_query), "%s", query);
    snprintf(s_snap.search_message, sizeof(s_snap.search_message), "正在搜索城市…");
    s_snap.search_revision++;
    xSemaphoreGive(s_lock);

    char url[320];
    if (!watch_weather_build_geocode_url(query, url, sizeof(url))) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_snap.search_state = WATCH_SEARCH_FAILED;
        snprintf(s_snap.search_message, sizeof(s_snap.search_message), "请至少输入2个字符");
        s_snap.search_revision++;
        xSemaphoreGive(s_lock);
        return;
    }

    char *body = NULL;
    size_t body_len = 0;
    fetch_err_t ferr = http_fetch_json(url, net_client, &body, &body_len);
    if (ferr != FETCH_OK) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_snap.search_state = WATCH_SEARCH_FAILED;
        snprintf(s_snap.search_message, sizeof(s_snap.search_message), "%s", fetch_err_message(ferr, false));
        s_snap.search_revision++;
        xSemaphoreGive(s_lock);
        return;
    }

    watch_weather_city_t results[WATCH_WEATHER_MAX_SEARCH];
    unsigned count = 0;
    bool ok = watch_weather_parse_geocode(body, body_len, results, WATCH_WEATHER_MAX_SEARCH, &count);
    weather_free(body);

    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (!ok) {
        s_snap.search_state = WATCH_SEARCH_FAILED;
        s_snap.search_count = 0;
        snprintf(s_snap.search_message, sizeof(s_snap.search_message), "搜索结果异常，请重试");
    } else if (count == 0) {
        s_snap.search_state = WATCH_SEARCH_EMPTY;
        s_snap.search_count = 0;
        snprintf(s_snap.search_message, sizeof(s_snap.search_message), "未找到匹配城市");
    } else {
        s_snap.search_state = WATCH_SEARCH_OK;
        s_snap.search_count = count;
        for (unsigned i = 0; i < count; ++i) s_snap.search_results[i] = results[i];
        snprintf(s_snap.search_message, sizeof(s_snap.search_message), "找到 %u 个城市", count);
    }
    s_snap.search_revision++;
    xSemaphoreGive(s_lock);
}

static void worker(void *arg)
{
    (void)arg;
    watch_power_client_t net_client = NULL;
    for (;;) {
        weather_cmd_t cmd;
        if (xQueueReceive(s_queue, &cmd, pdMS_TO_TICKS(60000))) {
            if (cmd.kind == CMD_SEARCH) {
                do_search(cmd.query, &net_client);
            } else if (cmd.kind == CMD_REFRESH_MANUAL) {
                do_refresh(true, &net_client);
            } else {
                int64_t now_us = esp_timer_get_time();
                xSemaphoreTake(s_lock, portMAX_DELAY);
                bool due = watch_weather_policy_auto_due(&s_policy, now_us);
                xSemaphoreGive(s_lock);
                if (due && !atomic_load(&s_blanked)) {
                    do_refresh(false, &net_client);
                }
            }
        } else {
            /* Periodic idle check: never fetch while screen is blanked or Wi-Fi is offline. */
            if (atomic_load(&s_blanked)) continue;
            watch_wifi_status(&s_wst);
            if (!s_wst.enabled || !s_wst.ip[0]) continue;
            int64_t now_us = esp_timer_get_time();
            xSemaphoreTake(s_lock, portMAX_DELAY);
            bool due = watch_weather_policy_auto_due(&s_policy, now_us);
            xSemaphoreGive(s_lock);
            if (due) {
                do_refresh(false, &net_client);
            }
        }
    }
}

static void load_saved_city(void)
{
    s_snap.city = *watch_weather_preset_at(0);
    nvs_handle_t nvs;
    if (nvs_open("pet_weather", NVS_READONLY, &nvs) != ESP_OK) return;
    watch_weather_city_t stored;
    size_t sz = sizeof(stored);
    if (nvs_get_blob(nvs, "city_v1", &stored, &sz) == ESP_OK && sz == sizeof(stored)) {
        stored.name[sizeof(stored.name) - 1] = '\0';
        stored.region[sizeof(stored.region) - 1] = '\0';
        if (watch_weather_city_valid(&stored)) {
            s_snap.city = stored;
        }
    }
    nvs_close(nvs);
}

esp_err_t watch_weather_init(void)
{
    if (s_lock) return ESP_OK;
    s_lock = xSemaphoreCreateMutex();
    s_queue = xQueueCreate(4, sizeof(weather_cmd_t));
    if (!s_lock || !s_queue) return ESP_ERR_NO_MEM;
    memset(&s_snap, 0, sizeof(s_snap));
    watch_weather_policy_init(&s_policy);
    load_saved_city();
    snprintf(s_snap.message, sizeof(s_snap.message), "等待联网更新");
    /* Worker never writes NVS/Flash directly; place its 12 KB TLS stack in PSRAM to protect internal SRAM. */
    return xTaskCreateWithCaps(worker, "watch_weather", 12288, NULL, 3, NULL,
                               MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS
               ? ESP_OK
               : ESP_ERR_NO_MEM;
}

void watch_weather_network_ready(void)
{
    if (!s_queue) return;
    weather_cmd_t cmd = { .kind = CMD_REFRESH_AUTO };
    xQueueSend(s_queue, &cmd, 0);
}

void watch_weather_set_blanked(bool blanked)
{
    atomic_store(&s_blanked, blanked);
}

esp_err_t watch_weather_request_refresh(void)
{
    if (!s_queue || !s_lock) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool busy = (s_snap.state == WATCH_WEATHER_UPDATING);
    xSemaphoreGive(s_lock);
    if (busy) return ESP_ERR_INVALID_STATE;
    weather_cmd_t cmd = { .kind = CMD_REFRESH_MANUAL };
    return xQueueSend(s_queue, &cmd, 0) == pdTRUE ? ESP_OK : ESP_ERR_INVALID_STATE;
}

esp_err_t watch_weather_request_search(const char *query)
{
    if (!s_queue || !s_lock || !query) return ESP_ERR_INVALID_ARG;
    weather_cmd_t cmd = { .kind = CMD_SEARCH };
    snprintf(cmd.query, sizeof(cmd.query), "%s", query);
    return xQueueSend(s_queue, &cmd, 0) == pdTRUE ? ESP_OK : ESP_ERR_INVALID_STATE;
}

esp_err_t watch_weather_set_city(const watch_weather_city_t *city)
{
    if (!s_lock || !watch_weather_city_valid(city)) return ESP_ERR_INVALID_ARG;
    watch_weather_city_t clean = *city;
    clean.name[sizeof(clean.name) - 1] = '\0';
    clean.region[sizeof(clean.region) - 1] = '\0';

    nvs_handle_t nvs;
    esp_err_t err = nvs_open("pet_weather", NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_blob(nvs, "city_v1", &clean, sizeof(clean));
        if (err == ESP_OK) err = nvs_commit(nvs);
        nvs_close(nvs);
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (err != ESP_OK) {
        s_snap.city_save_failed = true;
        s_snap.revision++;
        xSemaphoreGive(s_lock);
        return err;
    }
    bool changed = (s_snap.city.lat_e4 != clean.lat_e4 || s_snap.city.lon_e4 != clean.lon_e4 ||
                    strcmp(s_snap.city.name, clean.name) != 0);
    s_snap.city = clean;
    s_snap.city_save_failed = false;
    if (changed) {
        s_snap.has_data = false;
        s_snap.stale = true;
        s_snap.state = WATCH_WEATHER_IDLE;
        s_snap.updated_epoch = 0;
        snprintf(s_snap.message, sizeof(s_snap.message), "已切换城市，正在更新…");
        watch_weather_policy_on_city_changed(&s_policy);
    }
    s_snap.revision++;
    xSemaphoreGive(s_lock);

    if (changed) {
        watch_weather_request_refresh();
    }
    return ESP_OK;
}

void watch_weather_snapshot(watch_weather_snapshot_t *out)
{
    if (!out) return;
    if (!s_lock) {
        memset(out, 0, sizeof(*out));
        out->city = *watch_weather_preset_at(0);
        snprintf(out->message, sizeof(out->message), "天气服务未就绪");
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *out = s_snap;
    out->stale = watch_weather_policy_is_stale(&s_policy, esp_timer_get_time());
    xSemaphoreGive(s_lock);
}

bool watch_weather_scene_sky(chick_weather_t *out)
{
    if (!out || !s_lock) return false;
    int64_t now_us = esp_timer_get_time();
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool ok = watch_weather_policy_scene_sky(&s_policy, s_snap.has_data,
                                             s_snap.data.wmo_code, now_us, out);
    xSemaphoreGive(s_lock);
    return ok;
}
