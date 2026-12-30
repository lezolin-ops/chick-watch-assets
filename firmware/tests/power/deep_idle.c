#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_err.h"
esp_err_t bsp_display_backlight_off(void);
#include "../../main/watch_clock.c"

/* Stub state */
static bool g_usb_connected;
static bool g_deep_idle = true;
static bool g_pwr_irq_armed;
static bool g_boot_irq_armed;
static bool g_settings_active;
static bool g_settings_blanked;
static bool g_weather_blanked;
static bool g_power_blanked;
static bool g_panel_wake_fail;
static int g_gpio10_level;
static uint8_t g_pmu_intsts2;
static unsigned g_pmu_key_polls;
static unsigned g_home_clock_updates;
static unsigned g_rtc_writes;
static unsigned g_batlog_ticks;
static unsigned g_pet_paused;
static unsigned g_audio_stops;
static unsigned g_wake_signals;
static watch_wake_cb_t g_wake_cb;

const char *esp_err_to_name(esp_err_t err) { (void)err; return "test"; }
int64_t esp_timer_get_time(void) { return (int64_t)lv_tick_get() * 1000; }
bool usb_serial_jtag_is_connected(void) { return g_usb_connected; }
int gpio_get_level(int pin) { return pin == GPIO_NUM_10 ? g_gpio10_level : 1; }
i2c_master_bus_handle_t bsp_i2c_get_handle(void) { return (i2c_master_bus_handle_t)1; }
esp_err_t bsp_display_backlight_off(void) { return ESP_OK; }

esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t bus, const i2c_device_config_t *cfg, i2c_master_dev_handle_t *out)
{
    (void)bus;
    *out = (i2c_master_dev_handle_t)(uintptr_t)cfg->device_address;
    return ESP_OK;
}
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t dev, const uint8_t *buf, size_t n, int t)
{
    (void)t;
    uintptr_t addr = (uintptr_t)dev;
    if(addr == 0x51 && n >= 8 && buf[0] == 4) g_rtc_writes++;
    if(addr == 0x34 && n == 2 && buf[0] == 0x49) g_pmu_intsts2 &= (uint8_t)~buf[1];
    return ESP_OK;
}
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t dev, const uint8_t *w, size_t wn, uint8_t *r, size_t rn, int t)
{
    (void)wn; (void)t;
    uintptr_t addr = (uintptr_t)dev;
    memset(r, 0, rn);
    if(addr == 0x34 && w[0] == 0x49) {
        g_pmu_key_polls++;
        r[0] = g_pmu_intsts2;
    }
    return ESP_OK;
}

/* Watch subsystem stubs */
bool watch_power_deep_idle_enabled(void) { return g_deep_idle; }
bool watch_power_is_blanked(void) { return g_power_blanked; }
void watch_power_set_blanked(bool blanked) { g_power_blanked = blanked; if(!blanked) { g_pwr_irq_armed = false; g_boot_irq_armed = false; } }
esp_err_t watch_power_try_stop_network(void) { return ESP_OK; }
esp_err_t watch_power_register_wake_cb(watch_wake_cb_t cb) { g_wake_cb = cb; return ESP_OK; }
void watch_power_signal_wake(unsigned events) { g_wake_signals |= events; if(g_wake_cb) g_wake_cb(events); }
bool watch_power_arm_pwr_irq(bool enable) { g_pwr_irq_armed = enable; return true; }
bool watch_power_arm_boot_irq(bool enable) { g_boot_irq_armed = enable; return true; }
void watch_power_client_counts(uint8_t *c, uint8_t *a, uint8_t *n) { *c = *a = *n = 0; }
void watch_power_sleep_stats(uint64_t *e, uint64_t *s) { *e = 0; *s = 0; }
void watch_power_dump_clients(void) {}

bool watch_settings_active(void) { return g_settings_active; }
void watch_settings_exit(void) { g_settings_active = false; }
void watch_settings_set_blanked(bool blanked) { g_settings_blanked = blanked; }
unsigned watch_settings_brightness(void) { return 50; }

void watch_weather_set_blanked(bool blanked) { g_weather_blanked = blanked; }
void watch_audio_stop(void) { g_audio_stops++; }

void watch_home_clock_create(lv_obj_t *s) { (void)s; }
void watch_home_clock_update(const struct tm *t, bool valid) { (void)t; (void)valid; g_home_clock_updates++; }
void watch_standby_face_create(lv_obj_t *s) { (void)s; }
void watch_standby_face_update(const struct tm *t, bool valid) { (void)t; (void)valid; }
void watch_status_set_power(const char *text) { (void)text; }

void watch_steps_set_date(const struct tm *t, bool valid) { (void)t; (void)valid; }
bool watch_steps_get(uint32_t *steps, bool *failed) { *steps = 0; *failed = false; return true; }
void watch_steps_request_diagnostics(void) {}
void watch_steps_request_capture(void) {}
void watch_steps_request_reinitialize(void) {}
void watch_steps_request_format_test(unsigned f) { (void)f; }
void watch_wifi_status(watch_wifi_status_t *out) { memset(out, 0, sizeof(*out)); }

void watch_battery_log_tick(i2c_master_dev_handle_t pmu, unsigned mode, unsigned b, bool valid)
{ (void)pmu; (void)mode; (void)b; (void)valid; g_batlog_ticks++; }

esp_err_t watch_panel_init(void) { return ESP_OK; }
esp_err_t watch_panel_sleep(void) { return ESP_OK; }
esp_err_t watch_panel_wake(void) { return g_panel_wake_fail ? ESP_FAIL : ESP_OK; }
bool watch_panel_is_asleep(void) { return s_blanked; }
void watch_idle_diag_snapshot(unsigned phase) { (void)phase; }

void pet_set_paused(bool paused) { g_pet_paused = paused ? 1 : 0; }
void pet_enter_sleep(void) {}
void pet_exit_sleep(void) {}
pet_sleep_phase_t pet_get_sleep_phase(void) { return (pet_sleep_phase_t)0; }

static void advance_ms(uint32_t total_ms, uint32_t step_ms)
{
    for(uint32_t t = 0; t < total_ms; t += step_ms) {
        lv_tick_inc(step_ms);
        lv_timer_handler();
    }
}

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *p)
{ (void)a; (void)p; lv_display_flush_ready(d); }

int main(void)
{
    lv_init();
    static uint8_t fb[410 * 10 * 2];
    lv_display_t *disp = lv_display_create(410, 502);
    assert(disp);
    lv_display_set_buffers(disp, fb, NULL, sizeof(fb), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_obj_t *pet = lv_screen_active();
    watch_clock_create(pet);
    assert(s_showing && !s_blanked);
    assert(!lv_timer_get_paused(s_key_timer));
    assert(!g_pwr_irq_armed);

    /* 1. Wait 61s in standby clock -> transitions into black screen deep idle (battery, no USB). */
    advance_ms(61000, 100);
    assert(s_blanked && g_power_blanked && g_settings_blanked && g_weather_blanked);
    assert(lv_timer_get_paused(s_key_timer));
    assert(g_pwr_irq_armed);
    assert(s_deep_idle_timers);

    /* 2. Simulate 60s of black screen: ZERO PMU key polls, ZERO home_clock updates, only 2 slow ticks! */
    unsigned polls_before = g_pmu_key_polls;
    unsigned home_before = g_home_clock_updates;
    unsigned ticks_before = g_batlog_ticks;
    advance_ms(60000, 100);
    assert(g_pmu_key_polls == polls_before);
    assert(g_home_clock_updates == home_before);
    assert(g_batlog_ticks - ticks_before == 2);

    /* 3. Simulate SNTP network time ready during black screen -> wakes tick_cb immediately to write RTC. */
    unsigned rtc_before = g_rtc_writes;
    watch_clock_network_time_ready();
    lv_timer_handler();
    assert(g_rtc_writes == rtc_before + 1);
    assert(s_blanked && lv_timer_get_paused(s_key_timer));

    /* 4. Simulate GPIO10 glitch (no AXP short press) -> 1.5s burst then cleanly re-arms IRQ & pauses key_cb. */
    g_gpio10_level = 1;
    watch_power_signal_wake(WATCH_WAKE_PWR);
    assert(!lv_timer_get_paused(s_key_timer));
    advance_ms(500, 100);
    assert(!lv_timer_get_paused(s_key_timer));
    g_gpio10_level = 0;
    advance_ms(1200, 100);
    assert(s_blanked && lv_timer_get_paused(s_key_timer) && g_pwr_irq_armed);

    /* 5. Simulate real PWR short press -> GPIO10 wake + AXP 0x49 bit 3 -> wakes watch & restores active timers! */
    g_gpio10_level = 1;
    watch_power_signal_wake(WATCH_WAKE_PWR);
    advance_ms(200, 100);
    g_gpio10_level = 0;
    g_pmu_intsts2 = 8;
    home_before = g_home_clock_updates;
    advance_ms(100, 100);
    assert(!s_blanked && !s_showing && !g_power_blanked && !g_settings_blanked && !g_weather_blanked);
    assert(!lv_timer_get_paused(s_key_timer) && !g_pwr_irq_armed && !s_deep_idle_timers);
    assert(g_home_clock_updates == home_before + 1);

    /* 6. Re-enter black screen, then verify panel wake failure keeps timers resumed for retry. */
    show_clock();
    advance_ms(61000, 100);
    assert(s_blanked && lv_timer_get_paused(s_key_timer) && g_pwr_irq_armed);
    g_panel_wake_fail = true;
    watch_power_signal_wake(WATCH_WAKE_PWR);
    g_pmu_intsts2 = 8;
    advance_ms(100, 100);
    assert(!lv_timer_get_paused(s_key_timer) && !g_pwr_irq_armed);
    g_panel_wake_fail = false;
    g_pmu_intsts2 = 8;
    advance_ms(100, 100);
    assert(!s_blanked && !s_showing);

    /* 7. USB attached during black screen -> keeps 100ms PWR polling and 1s tick active. */
    g_usb_connected = true;
    show_clock();
    advance_ms(61000, 100);
    assert(s_blanked && !lv_timer_get_paused(s_key_timer) && !g_pwr_irq_armed && !s_deep_idle_timers);

    /* 8. IMU wrist-raise during battery black screen -> wakes directly to pet home & restores timers. */
    g_usb_connected = false;
    apply_blank_timers(true);
    assert(s_blanked && lv_timer_get_paused(s_key_timer) && g_pwr_irq_armed);
    home_before = g_home_clock_updates;
    watch_power_signal_wake(WATCH_WAKE_WRIST);
    assert(!s_blanked && !s_showing && !g_power_blanked && !g_settings_blanked && !g_weather_blanked);
    assert(!lv_timer_get_paused(s_key_timer) && !g_pwr_irq_armed && !s_deep_idle_timers);
    assert(g_home_clock_updates == home_before + 1);

    puts("PASS: deep-idle black-screen cuts LVGL/I2C wakeups (0 key polls, 0 hidden home updates, 2 ticks/60s), wakes on PWR IRQ / WRIST / SNTP / USB, handles glitch & panel-wake failure");
    return 0;
}
