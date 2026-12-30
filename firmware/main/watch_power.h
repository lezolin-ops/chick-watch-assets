#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#ifndef WATCH_POWER_ENABLED
#define WATCH_POWER_ENABLED 1
#endif
#ifndef WATCH_OPT_DFS
#define WATCH_OPT_DFS 1
#endif
#ifndef WATCH_OPT_TICK
#define WATCH_OPT_TICK 1
#endif
#ifndef WATCH_OPT_SCENE
#define WATCH_OPT_SCENE 1
#endif
#ifndef WATCH_OPT_SLEEP
#define WATCH_OPT_SLEEP 1
#endif
#ifndef WATCH_OPT_DEEP_IDLE
#define WATCH_OPT_DEEP_IDLE 1
#endif
#ifndef WATCH_OPT_WRIST_WAKE
#define WATCH_OPT_WRIST_WAKE 1
#endif

/* Called under the display lock. Bright UI retains a NO_LIGHT_SLEEP lock. */
esp_err_t watch_power_init(void);
void watch_power_set_blanked(bool blanked);
bool watch_power_deep_idle_enabled(void);
bool watch_power_is_blanked(void);

enum {
    WATCH_WAKE_BOOT  = 1,
    WATCH_WAKE_PWR   = 2,
    WATCH_WAKE_TIME  = 4,
    WATCH_WAKE_WRIST = 8,
};
typedef void (*watch_wake_cb_t)(unsigned events);
esp_err_t watch_power_register_wake_cb(watch_wake_cb_t cb);
/* Safe from ISR or task context; wakes LVGL task to run registered callbacks. */
void watch_power_signal_wake(unsigned events);
/* One-shot level GPIO IRQs preserve ESP32-S3 light-sleep level wakeup mode. */
bool watch_power_arm_boot_irq(bool enable);
bool watch_power_arm_pwr_irq(bool enable);
uint32_t watch_power_wake_count(void);
bool watch_power_network_may_stop(void);
esp_err_t watch_power_try_stop_network(void);
bool watch_power_sleep_wifi_off(void);
/* Stored in NVS, default false (retain connection). UI binding is deferred. */
esp_err_t watch_power_set_sleep_wifi_off(bool enabled);

/* Application leases are task-context only, never from an ISR. Acquire for
 * actual work, release on completion/cancel/error; no app owns global PM. */
typedef struct watch_power_client *watch_power_client_t;
enum { WATCH_POWER_CPU = 1, WATCH_POWER_AWAKE = 2, WATCH_POWER_NETWORK = 4 };
esp_err_t watch_power_client_create(const char *name, unsigned needs, watch_power_client_t *out);
esp_err_t watch_power_client_acquire(watch_power_client_t client);
esp_err_t watch_power_client_release(watch_power_client_t client);
esp_err_t watch_power_client_delete(watch_power_client_t client);
void watch_power_dump_clients(void);
void watch_power_client_counts(uint8_t *cpu,uint8_t *awake,uint8_t *network);

esp_err_t watch_power_try_stop_offline_network(void);
void watch_power_sleep_stats(uint64_t *elapsed_us,uint64_t *slept_us);
