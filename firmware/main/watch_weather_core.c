/* Pure-C Open-Meteo JSON parser, city presets, WMO mapping, and monotonic refresh policy.
 * Zero dynamic allocation and zero ESP-IDF/LVGL dependencies for strict host testing. */
#include "watch_weather_core.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const watch_weather_city_t k_presets[] = {
    { "上海", "中国", 312304, 1214737 },
    { "北京", "中国", 399042, 1164074 },
    { "广州", "广东", 231291, 1132644 },
    { "深圳", "广东", 225431, 1140579 },
    { "杭州", "浙江", 302741, 1201551 },
    { "成都", "四川", 305728, 1040668 },
    { "南京", "江苏", 320603, 1187969 },
    { "武汉", "湖北", 305928, 1143055 },
    { "重庆", "中国", 295630, 1065516 },
    { "西安", "陕西", 343416, 1089398 },
    { "苏州", "江苏", 312989, 1205853 },
    { "天津", "中国", 390842, 1172010 },
    { "长沙", "湖南", 282282, 1129388 },
    { "青岛", "山东", 360671, 1203826 },
    { "厦门", "福建", 244798, 1180894 },
    { "郑州", "河南", 347466, 1136254 },
    { "合肥", "安徽", 318206, 1172272 },
    { "昆明", "云南", 248801, 1028329 },
    { "福州", "福建", 260745, 1192965 },
    { "香港", "中国", 223193, 1141694 },
};

unsigned watch_weather_preset_count(void)
{
    return (unsigned)(sizeof(k_presets) / sizeof(k_presets[0]));
}

const watch_weather_city_t *watch_weather_preset_at(unsigned index)
{
    if (index >= watch_weather_preset_count()) return NULL;
    return &k_presets[index];
}

bool watch_weather_city_valid(const watch_weather_city_t *city)
{
    if (!city || !city->name[0]) return false;
    if (city->lat_e4 < -900000 || city->lat_e4 > 900000) return false;
    if (city->lon_e4 < -1800000 || city->lon_e4 > 1800000) return false;
    return true;
}

const char *watch_weather_wmo_label(int16_t wmo)
{
    switch (wmo) {
    case 0: return "晴";
    case 1: return "少云";
    case 2: return "多云";
    case 3: return "阴";
    case 45: case 48: return "有雾";
    case 51: case 53: case 55: return "毛毛雨";
    case 56: case 57: return "冻雨";
    case 61: return "小雨";
    case 63: return "中雨";
    case 65: return "大雨";
    case 66: case 67: return "冻雨";
    case 71: case 77: return "小雪";
    case 73: return "中雪";
    case 75: return "大雪";
    case 80: case 81: case 82: return "阵雨";
    case 85: case 86: return "阵雪";
    case 95: case 96: case 99: return "雷阵雨";
    default: return "未知";
    }
}

chick_weather_t watch_weather_wmo_to_sky(int16_t wmo)
{
    if (wmo == 0 || wmo == 1) return SKY_CLEAR;
    if (wmo == 2 || wmo == 3 || wmo == 45 || wmo == 48) return SKY_CLOUD;
    if ((wmo >= 51 && wmo <= 67) || (wmo >= 71 && wmo <= 77) ||
        (wmo >= 80 && wmo <= 86) || (wmo >= 95 && wmo <= 99)) {
        return SKY_RAIN;
    }
    return SKY_CLOUD;
}

static int round_c10_to_int(int16_t c10)
{
    return c10 >= 0 ? (c10 + 5) / 10 : (c10 - 5) / 10;
}

void watch_weather_format_temp_whole(int16_t c10, char *buf, size_t cap)
{
    if (!buf || !cap) return;
    snprintf(buf, cap, "%d°C", round_c10_to_int(c10));
}

void watch_weather_format_temp_one(int16_t c10, char *buf, size_t cap)
{
    if (!buf || !cap) return;
    int abs_v = c10 < 0 ? -c10 : c10;
    snprintf(buf, cap, "%s%d.%d°C", c10 < 0 ? "-" : "", abs_v / 10, abs_v % 10);
}

void watch_weather_format_range(int16_t min_c10, int16_t max_c10, char *buf, size_t cap)
{
    if (!buf || !cap) return;
    snprintf(buf, cap, "%d~%d°C", round_c10_to_int(min_c10), round_c10_to_int(max_c10));
}

/* ---------------- Monotonic policy ---------------- */

void watch_weather_policy_init(watch_weather_policy_t *p)
{
    memset(p, 0, sizeof(*p));
    p->last_rain_us = -1;
}

void watch_weather_policy_on_success(watch_weather_policy_t *p, int16_t wmo_code, int64_t now_us)
{
    p->fail_stage = 0;
    p->next_retry_us = 0;
    p->last_ok_us = now_us;
    p->has_ok = true;
    if (watch_weather_wmo_to_sky(wmo_code) == SKY_RAIN) {
        p->last_rain_us = now_us;
    }
}

unsigned watch_weather_policy_on_failure(watch_weather_policy_t *p, int64_t now_us)
{
    static const unsigned k_backoff_s[WATCH_WEATHER_MAX_AUTO_RETRY] = { 120u, 300u, 900u };
    unsigned delay_s;
    if (p->fail_stage < WATCH_WEATHER_MAX_AUTO_RETRY) {
        delay_s = k_backoff_s[p->fail_stage];
        p->fail_stage++;
    } else {
        /* Cap at regular refresh cadence once bounded fast retries are exhausted. */
        delay_s = (unsigned)(WATCH_WEATHER_REFRESH_US / 1000000LL);
    }
    p->next_retry_us = now_us + (int64_t)delay_s * 1000000LL;
    return delay_s;
}

void watch_weather_policy_on_city_changed(watch_weather_policy_t *p)
{
    p->fail_stage = 0;
    p->next_retry_us = 0;
    p->last_rain_us = -1;
    p->has_ok = false;
}

bool watch_weather_policy_is_stale(const watch_weather_policy_t *p, int64_t now_us)
{
    if (!p->has_ok) return true;
    if (now_us < p->last_ok_us) return false;
    return (now_us - p->last_ok_us) >= WATCH_WEATHER_STALE_US;
}

bool watch_weather_policy_auto_due(const watch_weather_policy_t *p, int64_t now_us)
{
    if (p->next_retry_us > 0) {
        return now_us >= p->next_retry_us;
    }
    if (!p->has_ok) return true;
    if (now_us < p->last_ok_us) return false;
    return (now_us - p->last_ok_us) >= WATCH_WEATHER_REFRESH_US;
}

bool watch_weather_policy_scene_sky(const watch_weather_policy_t *p, bool has_data,
                                    int16_t wmo_code, int64_t now_us, chick_weather_t *out)
{
    if (!p || !out || !has_data || watch_weather_policy_is_stale(p, now_us)) return false;
    chick_weather_t sky = watch_weather_wmo_to_sky(wmo_code);
    if (sky == SKY_RAIN) {
        *out = SKY_RAIN;
        return true;
    }
    if (p->last_rain_us >= 0 && now_us >= p->last_rain_us &&
        (now_us - p->last_rain_us) < WATCH_WEATHER_AFTER_RAIN_US) {
        *out = SKY_AFTER;
        return true;
    }
    *out = sky;
    return true;
}

/* ---------------- URL builders ---------------- */

static void format_coord(int32_t e4, char *buf, size_t cap)
{
    int32_t abs_v = e4 < 0 ? -e4 : e4;
    snprintf(buf, cap, "%s%ld.%04ld", e4 < 0 ? "-" : "",
             (long)(abs_v / 10000), (long)(abs_v % 10000));
}

bool watch_weather_build_forecast_url(const watch_weather_city_t *city, char *buf, size_t cap)
{
    if (!watch_weather_city_valid(city) || !buf || cap < 64) return false;
    char lat[20], lon[20];
    format_coord(city->lat_e4, lat, sizeof(lat));
    format_coord(city->lon_e4, lon, sizeof(lon));
    int n = snprintf(buf, cap,
        "https://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s"
        "&current=temperature_2m,relative_humidity_2m,weather_code,is_day"
        "&daily=weather_code,temperature_2m_max,temperature_2m_min"
        "&timezone=auto&forecast_days=3",
        lat, lon);
    return n > 0 && (size_t)n < cap;
}

bool watch_weather_build_geocode_url(const char *query, char *buf, size_t cap)
{
    if (!query || !buf || cap < 96) return false;
    /* Trim leading/trailing ASCII whitespace */
    while (*query == ' ' || *query == '\t') query++;
    size_t qlen = strlen(query);
    while (qlen > 0 && (query[qlen - 1] == ' ' || query[qlen - 1] == '\t')) qlen--;
    if (qlen < 2 || qlen > 35) return false;

    static const char k_prefix[] = "https://geocoding-api.open-meteo.com/v1/search?name=";
    static const char k_suffix[] = "&count=5&language=en&format=json";
    size_t pos = 0;
    size_t plen = sizeof(k_prefix) - 1;
    size_t slen = sizeof(k_suffix) - 1;
    if (plen + slen + 1 >= cap) return false;
    memcpy(buf, k_prefix, plen);
    pos = plen;

    static const char hex[] = "0123456789ABCDEF";
    for (size_t i = 0; i < qlen; ++i) {
        unsigned char c = (unsigned char)query[i];
        bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                          (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
        if (unreserved) {
            if (pos + 1 + slen >= cap) return false;
            buf[pos++] = (char)c;
        } else {
            if (pos + 3 + slen >= cap) return false;
            buf[pos++] = '%';
            buf[pos++] = hex[c >> 4];
            buf[pos++] = hex[c & 0xF];
        }
    }
    memcpy(buf + pos, k_suffix, slen + 1);
    return true;
}

/* ---------------- Strict zero-allocation JSON scanner ---------------- */

typedef struct {
    const char *s;
    size_t len;
    size_t pos;
    unsigned depth;
} jscan_t;

#define JSCAN_MAX_DEPTH 16u

static void j_ws(jscan_t *j)
{
    while (j->pos < j->len) {
        char c = j->s[j->pos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') j->pos++;
        else break;
    }
}

static bool j_consume(jscan_t *j, char ch)
{
    j_ws(j);
    if (j->pos < j->len && j->s[j->pos] == ch) {
        j->pos++;
        return true;
    }
    return false;
}

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void append_utf8(char *out, size_t cap, size_t *w, uint32_t cp)
{
    if (!out || cap == 0) return;
    if (cp < 0x80) {
        if (*w + 1 < cap) out[(*w)++] = (char)cp;
    } else if (cp < 0x800) {
        if (*w + 2 < cap) {
            out[(*w)++] = (char)(0xC0 | (cp >> 6));
            out[(*w)++] = (char)(0x80 | (cp & 0x3F));
        }
    } else if (cp < 0x10000) {
        if (*w + 3 < cap) {
            out[(*w)++] = (char)(0xE0 | (cp >> 12));
            out[(*w)++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            out[(*w)++] = (char)(0x80 | (cp & 0x3F));
        }
    }
}

/* Parses a JSON string. If out != NULL, writes decoded NUL-terminated UTF-8 (clamped to cap-1). */
static bool j_string(jscan_t *j, char *out, size_t cap, size_t *out_len)
{
    j_ws(j);
    if (j->pos >= j->len || j->s[j->pos] != '"') return false;
    j->pos++;
    size_t w = 0;
    while (j->pos < j->len) {
        unsigned char c = (unsigned char)j->s[j->pos++];
        if (c == '"') {
            if (out && cap > 0) out[w] = '\0';
            if (out_len) *out_len = w;
            return true;
        }
        if (c < 0x20) return false; /* unescaped control char is invalid JSON */
        if (c == '\\') {
            if (j->pos >= j->len) return false;
            char esc = j->s[j->pos++];
            char decoded = 0;
            switch (esc) {
            case '"':  decoded = '"'; break;
            case '\\': decoded = '\\'; break;
            case '/':  decoded = '/'; break;
            case 'b':  decoded = '\b'; break;
            case 'f':  decoded = '\f'; break;
            case 'n':  decoded = '\n'; break;
            case 'r':  decoded = '\r'; break;
            case 't':  decoded = '\t'; break;
            case 'u': {
                if (j->pos + 4 > j->len) return false;
                uint32_t cp = 0;
                for (int k = 0; k < 4; ++k) {
                    int hv = hex_val(j->s[j->pos++]);
                    if (hv < 0) return false;
                    cp = (cp << 4) | (uint32_t)hv;
                }
                if (cp >= 0x20 && cp != 0x7F) append_utf8(out, cap, &w, cp);
                continue;
            }
            default:
                return false;
            }
            if (out && w + 1 < cap) out[w++] = decoded;
        } else {
            if (out && w + 1 < cap) out[w++] = (char)c;
        }
    }
    return false;
}

static bool j_number(jscan_t *j, double *out, bool *is_int)
{
    j_ws(j);
    if (j->pos >= j->len) return false;
    size_t start = j->pos;
    bool saw_frac_or_exp = false;

    if (j->s[j->pos] == '-') j->pos++;
    if (j->pos >= j->len) return false;
    if (j->s[j->pos] == '0') {
        j->pos++;
        if (j->pos < j->len && j->s[j->pos] >= '0' && j->s[j->pos] <= '9') return false;
    } else if (j->s[j->pos] >= '1' && j->s[j->pos] <= '9') {
        while (j->pos < j->len && j->s[j->pos] >= '0' && j->s[j->pos] <= '9') j->pos++;
    } else {
        return false;
    }
    if (j->pos < j->len && j->s[j->pos] == '.') {
        saw_frac_or_exp = true;
        j->pos++;
        if (j->pos >= j->len || j->s[j->pos] < '0' || j->s[j->pos] > '9') return false;
        while (j->pos < j->len && j->s[j->pos] >= '0' && j->s[j->pos] <= '9') j->pos++;
    }
    if (j->pos < j->len && (j->s[j->pos] == 'e' || j->s[j->pos] == 'E')) {
        saw_frac_or_exp = true;
        j->pos++;
        if (j->pos < j->len && (j->s[j->pos] == '+' || j->s[j->pos] == '-')) j->pos++;
        if (j->pos >= j->len || j->s[j->pos] < '0' || j->s[j->pos] > '9') return false;
        while (j->pos < j->len && j->s[j->pos] >= '0' && j->s[j->pos] <= '9') j->pos++;
    }

    size_t nlen = j->pos - start;
    if (nlen == 0 || nlen >= 48) return false;
    char tmp[48];
    memcpy(tmp, j->s + start, nlen);
    tmp[nlen] = '\0';
    char *endptr = NULL;
    double val = strtod(tmp, &endptr);
    if (!endptr || *endptr != '\0' || !isfinite(val)) return false;
    if (out) *out = val;
    if (is_int) *is_int = !saw_frac_or_exp;
    return true;
}

static bool j_skip_value(jscan_t *j);

static bool j_skip_array(jscan_t *j)
{
    if (!j_consume(j, '[')) return false;
    if (++j->depth > JSCAN_MAX_DEPTH) return false;
    if (j_consume(j, ']')) { j->depth--; return true; }
    for (;;) {
        if (!j_skip_value(j)) return false;
        if (j_consume(j, ',')) continue;
        if (j_consume(j, ']')) { j->depth--; return true; }
        return false;
    }
}

static bool j_skip_object(jscan_t *j)
{
    if (!j_consume(j, '{')) return false;
    if (++j->depth > JSCAN_MAX_DEPTH) return false;
    if (j_consume(j, '}')) { j->depth--; return true; }
    for (;;) {
        if (!j_string(j, NULL, 0, NULL)) return false;
        if (!j_consume(j, ':')) return false;
        if (!j_skip_value(j)) return false;
        if (j_consume(j, ',')) continue;
        if (j_consume(j, '}')) { j->depth--; return true; }
        return false;
    }
}

static bool j_skip_value(jscan_t *j)
{
    j_ws(j);
    if (j->pos >= j->len) return false;
    char c = j->s[j->pos];
    if (c == '"') return j_string(j, NULL, 0, NULL);
    if (c == '{') return j_skip_object(j);
    if (c == '[') return j_skip_array(j);
    if (c == '-' || (c >= '0' && c <= '9')) return j_number(j, NULL, NULL);
    if (j->pos + 4 <= j->len && memcmp(j->s + j->pos, "true", 4) == 0) { j->pos += 4; return true; }
    if (j->pos + 5 <= j->len && memcmp(j->s + j->pos, "false", 5) == 0) { j->pos += 5; return true; }
    if (j->pos + 4 <= j->len && memcmp(j->s + j->pos, "null", 4) == 0) { j->pos += 4; return true; }
    return false;
}

static bool parse_digits(const char *s, unsigned count, int *out)
{
    int v = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
        v = v * 10 + (s[i] - '0');
    }
    *out = v;
    return true;
}

static bool valid_iso_date(const char *s)
{
    int y, m, d;
    if (strlen(s) != 10 || s[4] != '-' || s[7] != '-') return false;
    if (!parse_digits(s, 4, &y) || !parse_digits(s + 5, 2, &m) || !parse_digits(s + 8, 2, &d)) return false;
    return y >= 2020 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

static bool valid_iso_datetime(const char *s)
{
    int y, m, d, hh, mm;
    if (strlen(s) != 16 || s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':') return false;
    if (!parse_digits(s, 4, &y) || !parse_digits(s + 5, 2, &m) || !parse_digits(s + 8, 2, &d) ||
        !parse_digits(s + 11, 2, &hh) || !parse_digits(s + 14, 2, &mm)) return false;
    return y >= 2020 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= 31 &&
           hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59;
}

static bool to_temp_c10(double v, int16_t *out)
{
    if (!isfinite(v) || v < -90.0 || v > 70.0) return false;
    long scaled = lround(v * 10.0);
    if (scaled < -900 || scaled > 700) return false;
    *out = (int16_t)scaled;
    return true;
}

static bool to_wmo(double v, bool is_int, int16_t *out)
{
    if (!is_int || !isfinite(v) || v < 0.0 || v > 99.0) return false;
    long code = lround(v);
    if (code < 0 || code > 99) return false;
    *out = (int16_t)code;
    return true;
}

static bool parse_current_obj(jscan_t *j, watch_weather_data_t *d)
{
    if (!j_consume(j, '{')) return false;
    if (++j->depth > JSCAN_MAX_DEPTH) return false;
    unsigned seen = 0; /* bits: 0=temp, 1=hum, 2=wmo, 3=is_day, 4=time */
    if (!j_consume(j, '}')) {
        for (;;) {
            char key[40];
            if (!j_string(j, key, sizeof(key), NULL)) return false;
            if (!j_consume(j, ':')) return false;
            if (strcmp(key, "temperature_2m") == 0) {
                double v = 0;
                if (!j_number(j, &v, NULL) || !to_temp_c10(v, &d->temp_c10)) return false;
                seen |= 1u << 0;
            } else if (strcmp(key, "relative_humidity_2m") == 0) {
                double v = 0;
                if (!j_number(j, &v, NULL) || v < 0.0 || v > 100.0) return false;
                d->humidity = (uint8_t)lround(v);
                seen |= 1u << 1;
            } else if (strcmp(key, "weather_code") == 0) {
                double v = 0; bool is_i = false;
                if (!j_number(j, &v, &is_i) || !to_wmo(v, is_i, &d->wmo_code)) return false;
                seen |= 1u << 2;
            } else if (strcmp(key, "is_day") == 0) {
                double v = 0; bool is_i = false;
                if (!j_number(j, &v, &is_i) || !is_i || (v != 0.0 && v != 1.0)) return false;
                d->is_day = (uint8_t)(v > 0.5 ? 1 : 0);
                seen |= 1u << 3;
            } else if (strcmp(key, "time") == 0) {
                if (!j_string(j, d->observed_at, sizeof(d->observed_at), NULL)) return false;
                if (!valid_iso_datetime(d->observed_at)) return false;
                seen |= 1u << 4;
            } else {
                if (!j_skip_value(j)) return false;
            }
            if (j_consume(j, ',')) continue;
            if (j_consume(j, '}')) break;
            return false;
        }
    }
    j->depth--;
    return seen == 0x1Fu;
}

static bool parse_daily_str_arr(jscan_t *j, char out[][12], unsigned *out_count)
{
    if (!j_consume(j, '[')) return false;
    unsigned n = 0;
    if (!j_consume(j, ']')) {
        for (;;) {
            char tmp[20];
            if (!j_string(j, tmp, sizeof(tmp), NULL)) return false;
            if (!valid_iso_date(tmp)) return false;
            if (n < WATCH_WEATHER_MAX_DAYS) {
                snprintf(out[n], 12, "%s", tmp);
                n++;
            }
            if (j_consume(j, ',')) continue;
            if (j_consume(j, ']')) break;
            return false;
        }
    }
    *out_count = n;
    return n > 0;
}

static bool parse_daily_num_arr(jscan_t *j, int16_t *out, bool is_wmo, unsigned *out_count)
{
    if (!j_consume(j, '[')) return false;
    unsigned n = 0;
    if (!j_consume(j, ']')) {
        for (;;) {
            double v = 0; bool is_i = false;
            if (!j_number(j, &v, &is_i)) return false;
            int16_t parsed = 0;
            bool ok = is_wmo ? to_wmo(v, is_i, &parsed) : to_temp_c10(v, &parsed);
            if (!ok) return false;
            if (n < WATCH_WEATHER_MAX_DAYS) {
                out[n++] = parsed;
            }
            if (j_consume(j, ',')) continue;
            if (j_consume(j, ']')) break;
            return false;
        }
    }
    *out_count = n;
    return n > 0;
}

static bool parse_daily_obj(jscan_t *j, watch_weather_data_t *d)
{
    if (!j_consume(j, '{')) return false;
    if (++j->depth > JSCAN_MAX_DEPTH) return false;
    char dates[WATCH_WEATHER_MAX_DAYS][12] = {{0}};
    int16_t wmos[WATCH_WEATHER_MAX_DAYS] = {0};
    int16_t tmax[WATCH_WEATHER_MAX_DAYS] = {0};
    int16_t tmin[WATCH_WEATHER_MAX_DAYS] = {0};
    unsigned n_date = 0, n_wmo = 0, n_max = 0, n_min = 0;
    unsigned seen = 0;

    if (!j_consume(j, '}')) {
        for (;;) {
            char key[40];
            if (!j_string(j, key, sizeof(key), NULL)) return false;
            if (!j_consume(j, ':')) return false;
            if (strcmp(key, "time") == 0) {
                if (!parse_daily_str_arr(j, dates, &n_date)) return false;
                seen |= 1u << 0;
            } else if (strcmp(key, "weather_code") == 0) {
                if (!parse_daily_num_arr(j, wmos, true, &n_wmo)) return false;
                seen |= 1u << 1;
            } else if (strcmp(key, "temperature_2m_max") == 0) {
                if (!parse_daily_num_arr(j, tmax, false, &n_max)) return false;
                seen |= 1u << 2;
            } else if (strcmp(key, "temperature_2m_min") == 0) {
                if (!parse_daily_num_arr(j, tmin, false, &n_min)) return false;
                seen |= 1u << 3;
            } else {
                if (!j_skip_value(j)) return false;
            }
            if (j_consume(j, ',')) continue;
            if (j_consume(j, '}')) break;
            return false;
        }
    }
    j->depth--;
    if (seen != 0x0Fu) return false;
    if (n_date == 0 || n_date != n_wmo || n_date != n_max || n_date != n_min) return false;
    for (unsigned i = 0; i < n_date; ++i) {
        if (tmin[i] > tmax[i]) return false;
        snprintf(d->days[i].date, sizeof(d->days[i].date), "%s", dates[i]);
        d->days[i].wmo_code = wmos[i];
        d->days[i].temp_min_c10 = tmin[i];
        d->days[i].temp_max_c10 = tmax[i];
    }
    d->day_count = (uint8_t)n_date;
    return true;
}

bool watch_weather_parse_forecast(const char *json, size_t len, watch_weather_data_t *out)
{
    if (!json || len == 0 || !out) return false;
    watch_weather_data_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    jscan_t j = { .s = json, .len = len, .pos = 0, .depth = 0 };
    if (!j_consume(&j, '{')) return false;
    bool have_current = false, have_daily = false;
    if (!j_consume(&j, '}')) {
        for (;;) {
            char key[40];
            if (!j_string(&j, key, sizeof(key), NULL)) return false;
            if (!j_consume(&j, ':')) return false;
            if (strcmp(key, "current") == 0) {
                if (!parse_current_obj(&j, &tmp)) return false;
                have_current = true;
            } else if (strcmp(key, "daily") == 0) {
                if (!parse_daily_obj(&j, &tmp)) return false;
                have_daily = true;
            } else {
                if (!j_skip_value(&j)) return false;
            }
            if (j_consume(&j, ',')) continue;
            if (j_consume(&j, '}')) break;
            return false;
        }
    }
    j_ws(&j);
    if (j.pos != j.len) return false;
    if (!have_current || !have_daily) return false;
    *out = tmp;
    return true;
}

static bool j_optional_string(jscan_t *j, char *out, size_t cap)
{
    j_ws(j);
    if (j->pos + 4 <= j->len && memcmp(j->s + j->pos, "null", 4) == 0) {
        j->pos += 4;
        if (out && cap > 0) out[0] = '\0';
        return true;
    }
    return j_string(j, out, cap, NULL);
}

static bool parse_geocode_item(jscan_t *j, watch_weather_city_t *city, bool *valid_out)
{
    if (!j_consume(j, '{')) return false;
    if (++j->depth > JSCAN_MAX_DEPTH) return false;
    char name[WATCH_WEATHER_NAME_CAP] = {0};
    char admin1[32] = {0};
    char country_code[8] = {0};
    char country[32] = {0};
    double lat = 0.0, lon = 0.0;
    unsigned seen = 0;

    if (!j_consume(j, '}')) {
        for (;;) {
            char key[40];
            if (!j_string(j, key, sizeof(key), NULL)) return false;
            if (!j_consume(j, ':')) return false;
            if (strcmp(key, "name") == 0) {
                if (!j_string(j, name, sizeof(name), NULL)) return false;
                if (name[0]) seen |= 1u << 0;
            } else if (strcmp(key, "admin1") == 0) {
                if (!j_optional_string(j, admin1, sizeof(admin1))) return false;
            } else if (strcmp(key, "country_code") == 0) {
                if (!j_optional_string(j, country_code, sizeof(country_code))) return false;
            } else if (strcmp(key, "country") == 0) {
                if (!j_optional_string(j, country, sizeof(country))) return false;
            } else if (strcmp(key, "latitude") == 0) {
                if (!j_number(j, &lat, NULL)) return false;
                if (lat >= -90.0 && lat <= 90.0) seen |= 1u << 1;
            } else if (strcmp(key, "longitude") == 0) {
                if (!j_number(j, &lon, NULL)) return false;
                if (lon >= -180.0 && lon <= 180.0) seen |= 1u << 2;
            } else {
                if (!j_skip_value(j)) return false;
            }
            if (j_consume(j, ',')) continue;
            if (j_consume(j, '}')) break;
            return false;
        }
    }
    j->depth--;
    if (seen == 0x07u) {
        memset(city, 0, sizeof(*city));
        snprintf(city->name, sizeof(city->name), "%s", name);
        if (admin1[0] && country_code[0]) {
            snprintf(city->region, sizeof(city->region), "%s, %s", admin1, country_code);
        } else if (admin1[0]) {
            snprintf(city->region, sizeof(city->region), "%s", admin1);
        } else if (country[0]) {
            snprintf(city->region, sizeof(city->region), "%s", country);
        } else if (country_code[0]) {
            snprintf(city->region, sizeof(city->region), "%s", country_code);
        }
        city->lat_e4 = (int32_t)lround(lat * 10000.0);
        city->lon_e4 = (int32_t)lround(lon * 10000.0);
        *valid_out = watch_weather_city_valid(city);
    } else {
        *valid_out = false;
    }
    return true;
}

bool watch_weather_parse_geocode(const char *json, size_t len,
                                 watch_weather_city_t *out, unsigned max_out, unsigned *out_count)
{
    if (!json || len == 0 || !out_count || (max_out > 0 && !out)) return false;
    watch_weather_city_t tmp[WATCH_WEATHER_MAX_SEARCH];
    unsigned cap = max_out < WATCH_WEATHER_MAX_SEARCH ? max_out : WATCH_WEATHER_MAX_SEARCH;
    unsigned count = 0;

    jscan_t j = { .s = json, .len = len, .pos = 0, .depth = 0 };
    if (!j_consume(&j, '{')) return false;
    if (!j_consume(&j, '}')) {
        for (;;) {
            char key[40];
            if (!j_string(&j, key, sizeof(key), NULL)) return false;
            if (!j_consume(&j, ':')) return false;
            if (strcmp(key, "results") == 0) {
                j_ws(&j);
                if (j.pos + 4 <= j.len && memcmp(j.s + j.pos, "null", 4) == 0) {
                    j.pos += 4;
                } else {
                    if (!j_consume(&j, '[')) return false;
                    if (!j_consume(&j, ']')) {
                        for (;;) {
                            watch_weather_city_t item;
                            bool item_ok = false;
                            if (!parse_geocode_item(&j, &item, &item_ok)) return false;
                            if (item_ok && count < cap) tmp[count++] = item;
                            if (j_consume(&j, ',')) continue;
                            if (j_consume(&j, ']')) break;
                            return false;
                        }
                    }
                }
            } else {
                if (!j_skip_value(&j)) return false;
            }
            if (j_consume(&j, ',')) continue;
            if (j_consume(&j, '}')) break;
            return false;
        }
    }
    j_ws(&j);
    if (j.pos != j.len) return false;
    for (unsigned i = 0; i < count; ++i) out[i] = tmp[i];
    *out_count = count;
    return true;
}
