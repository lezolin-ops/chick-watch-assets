#pragma once
#include "esp_err.h"
#include "watch_weather_core.h"
#include <stdbool.h>

/* Initializes saved city from NVS and starts the background Open-Meteo worker. */
esp_err_t watch_weather_init(void);

/* Called from Wi-Fi IP_EVENT_STA_GOT_IP; schedules a refresh if no fresh data. */
void watch_weather_network_ready(void);

/* Mirrors display blanking state so background auto-refresh never runs while black. */
void watch_weather_set_blanked(bool blanked);

/* User-triggered manual refresh (non-blocking; enqueues work to worker). */
esp_err_t watch_weather_request_refresh(void);

/* User-triggered Open-Meteo Geocoding city search (non-blocking). */
esp_err_t watch_weather_request_search(const char *query);

/* Saves city to NVS atomically; retains previous city on NVS error. Triggers refresh on success. */
esp_err_t watch_weather_set_city(const watch_weather_city_t *city);

/* Thread-safe copy of latest state, cached weather, and search results for UI rendering. */
void watch_weather_snapshot(watch_weather_snapshot_t *out);

/* Thread-safe grassland sky query for chick_scene.c.
 * Returns true and writes *out when fresh real weather is available;
 * returns false when offline/unfetched/stale so caller falls back cleanly. */
bool watch_weather_scene_sky(chick_weather_t *out);
