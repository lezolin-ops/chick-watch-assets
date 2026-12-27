/* On-demand TX-only audio output for ESP32-S3-Touch-AMOLED-2.06 (ES8311 + PA GPIO46).
 *
 * Power-safety invariants:
 * - Never opens I2S RX or touches ES7210 microphone.
 * - Keeps ES8311 suspended, PA GPIO46 low (input+pulldown), and I2S TX disabled at boot
 *   and whenever idle for >1.5s or paused/blanked, so automatic light sleep is never blocked.
 * - Acquires WATCH_POWER_AWAKE only while hardware is actively open, and always releases on
 *   idle timeout, stop, or error. */
#include "watch_audio.h"
#include "watch_power.h"

#include <stdatomic.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_attr.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "nvs.h"
#include "bsp/esp32_s3_touch_amoled_2_06.h"

static const char *TAG = "watch_audio";

#define AUDIO_NVS_NS            "pet_audio"
#define AUDIO_IDLE_SUSPEND_MS   1500u
#define AUDIO_CHUNK_FRAMES      256u
/* Calibrated hardware ceiling below speaker clipping & USB transient brownout;
 * fine user volume (10..100%) is applied smoothly in PCM without I2C traffic. */
#define AUDIO_HW_VOL_CEILING    74

typedef enum {
    AUDIO_CMD_PLAY = 1,
    AUDIO_CMD_STOP = 2,
} audio_cmd_type_t;

typedef struct {
    audio_cmd_type_t type;
    chick_sfx_id_t id;
    uint8_t param;
    uint32_t seed;
} audio_cmd_t;

static QueueHandle_t s_queue;
static TaskHandle_t s_task;
static watch_power_client_t s_power;
static i2s_chan_handle_t s_tx_chan;
static const audio_codec_data_if_t *s_data_if;
static const audio_codec_ctrl_if_t *s_ctrl_if;
static const audio_codec_gpio_if_t *s_gpio_if;
static const audio_codec_if_t *s_es8311_if;
static esp_codec_dev_handle_t s_codec;

static atomic_bool s_enabled = WATCH_AUDIO_DEFAULT_ENABLED;
static atomic_uint_fast8_t s_volume = WATCH_AUDIO_DEFAULT_VOLUME;
static atomic_bool s_night_quiet = false;
static atomic_bool s_ready = false;
static bool s_hw_inited = false;
static bool s_hw_failed = false;
static bool s_hw_active = false;
static bool s_power_held = false;
/* Keep PCM work buffers & synth state in PSRAM BSS rather than on the worker stack. */
static EXT_RAM_BSS_ATTR chick_sfx_synth_t s_syn;
static EXT_RAM_BSS_ATTR int16_t s_mono[AUDIO_CHUNK_FRAMES];
static EXT_RAM_BSS_ATTR int16_t s_stereo[AUDIO_CHUNK_FRAMES * 2];

static void park_pa_gpio_low(void)
{
    /* Match boot peripheral snapshot (InputEn=1, OutputEn=0, Pulldown=1, level=0)
     * so PA stays shut down and never leaks or floats during light sleep. */
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << BSP_POWER_AMP_IO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
}

static bool audio_hw_lazy_init(void)
{
    if (s_hw_inited) return true;
    if (s_hw_failed) return false;

    i2c_master_bus_handle_t i2c_bus = bsp_i2c_get_handle();
    if (!i2c_bus) {
        if (bsp_i2c_init() != ESP_OK) {
            ESP_LOGE(TAG, "shared I2C unavailable");
            s_hw_failed = true;
            return false;
        }
        i2c_bus = bsp_i2c_get_handle();
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(CONFIG_BSP_I2S_NUM, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    esp_err_t err = i2s_new_channel(&chan_cfg, &s_tx_chan, NULL);
    if (err != ESP_OK || !s_tx_chan) {
        ESP_LOGE(TAG, "i2s_new_channel TX failed: %s", esp_err_to_name(err));
        s_hw_failed = true;
        return false;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(CHICK_SFX_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = BSP_I2S_MCLK,
            .bclk = BSP_I2S_SCLK,
            .ws = BSP_I2S_LCLK,
            .dout = BSP_I2S_DOUT,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    err = i2s_channel_init_std_mode(s_tx_chan, &std_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2s_channel_init_std_mode failed: %s", esp_err_to_name(err));
        i2s_del_channel(s_tx_chan);
        s_tx_chan = NULL;
        s_hw_failed = true;
        return false;
    }

    audio_codec_i2s_cfg_t i2s_if_cfg = {
        .port = CONFIG_BSP_I2S_NUM,
        .rx_handle = NULL,
        .tx_handle = s_tx_chan,
    };
    s_data_if = audio_codec_new_i2s_data(&i2s_if_cfg);
    s_gpio_if = audio_codec_new_gpio();
    audio_codec_i2c_cfg_t i2c_if_cfg = {
        .port = BSP_I2C_NUM,
        .addr = ES8311_CODEC_DEFAULT_ADDR,
        .bus_handle = i2c_bus,
    };
    s_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_if_cfg);

    if (!s_data_if || !s_gpio_if || !s_ctrl_if) {
        ESP_LOGE(TAG, "codec interface allocation failed");
        s_hw_failed = true;
        return false;
    }

    esp_codec_dev_hw_gain_t hw_gain = {
        .pa_voltage = 5.0f,
        .codec_dac_voltage = 3.3f,
    };
    es8311_codec_cfg_t es8311_cfg = {
        .ctrl_if = s_ctrl_if,
        .gpio_if = s_gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = BSP_POWER_AMP_IO,
        .pa_reverted = false,
        .master_mode = false,
        .use_mclk = true,
        .digital_mic = false,
        .invert_mclk = false,
        .invert_sclk = false,
        .hw_gain = hw_gain,
    };
    s_es8311_if = es8311_codec_new(&es8311_cfg);
    if (!s_es8311_if) {
        ESP_LOGE(TAG, "es8311_codec_new failed");
        s_hw_failed = true;
        return false;
    }

    esp_codec_dev_cfg_t dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_OUT,
        .codec_if = s_es8311_if,
        .data_if = s_data_if,
    };
    s_codec = esp_codec_dev_new(&dev_cfg);
    if (!s_codec) {
        ESP_LOGE(TAG, "esp_codec_dev_new failed");
        s_hw_failed = true;
        return false;
    }
    /* Ensure esp_codec_dev_close() calls es8311_enable(false) -> mute + PA off + suspend. */
    esp_codec_set_disable_when_closed(s_codec, true);
    s_hw_inited = true;
    ESP_LOGI(TAG, "ES8311 TX-only audio initialized (22050Hz 16-bit, auto-suspend %ums)", AUDIO_IDLE_SUSPEND_MS);
    return true;
}

static void audio_hw_suspend(void)
{
    if (s_hw_active && s_codec) {
        esp_codec_dev_set_out_mute(s_codec, true);
        esp_codec_dev_close(s_codec);
        s_hw_active = false;
    }
    park_pa_gpio_low();
    if (s_power_held && s_power) {
        watch_power_client_release(s_power);
        s_power_held = false;
    }
}

static bool audio_hw_resume(void)
{
    if (s_hw_active) return true;
    if (!audio_hw_lazy_init()) return false;

    if (WATCH_POWER_ENABLED && !s_power_held) {
        if (!s_power) {
            if (watch_power_client_create("watch_audio", WATCH_POWER_AWAKE, &s_power) != ESP_OK) {
                s_power = NULL;
            }
        }
        if (s_power && watch_power_client_acquire(s_power) == ESP_OK) {
            s_power_held = true;
        }
    }

    esp_codec_dev_sample_info_t fs = {
        .bits_per_sample = 16,
        .channel = 2,
        .sample_rate = CHICK_SFX_SAMPLE_RATE,
    };
    int ret = esp_codec_dev_open(s_codec, &fs);
    if (ret != ESP_CODEC_DEV_OK) {
        ESP_LOGW(TAG, "esp_codec_dev_open failed (%d)", ret);
        audio_hw_suspend();
        return false;
    }
    esp_codec_dev_set_out_vol(s_codec, AUDIO_HW_VOL_CEILING);
    esp_codec_dev_set_out_mute(s_codec, false);
    s_hw_active = true;

    /* Brief silent settle frame lets PA stabilize before audio ramp-in (click suppression). */
    memset(s_stereo, 0, sizeof(s_stereo));
    esp_codec_dev_write(s_codec, s_stereo, sizeof(s_stereo));
    return true;
}

static void audio_worker_task(void *arg)
{
    (void)arg;
    memset(&s_syn, 0, sizeof(s_syn));

    for (;;) {
        audio_cmd_t cmd;
        TickType_t wait_ticks = s_hw_active ? pdMS_TO_TICKS(AUDIO_IDLE_SUSPEND_MS) : portMAX_DELAY;
        if (xQueueReceive(s_queue, &cmd, wait_ticks) != pdTRUE) {
            /* Idle timeout reached: mute, power down PA & ES8311, disable I2S TX, release lock. */
            audio_hw_suspend();
            continue;
        }

        if (cmd.type == AUDIO_CMD_STOP) {
            chick_sfx_stop(&s_syn);
            audio_hw_suspend();
            continue;
        }

        if (cmd.type != AUDIO_CMD_PLAY) continue;

        /* Play loop (supports seamless preemption if a newer tap arrives mid-sound). */
        for (;;) {
            if (!audio_hw_resume()) break;
            chick_sfx_start(&s_syn, cmd.id, cmd.param, cmd.seed);

            bool preempted = false;
            bool stopped = false;
            while (chick_sfx_is_active(&s_syn)) {
                uint8_t vol = (uint8_t)atomic_load(&s_volume);
                size_t got = chick_sfx_render(&s_syn, s_mono, AUDIO_CHUNK_FRAMES, vol);
                if (got == 0) break;

                for (size_t i = 0; i < got; ++i) {
                    s_stereo[i * 2] = s_mono[i];
                    s_stereo[i * 2 + 1] = s_mono[i];
                }
                if (got < AUDIO_CHUNK_FRAMES) {
                    memset(s_stereo + got * 2, 0, (AUDIO_CHUNK_FRAMES - got) * 2 * sizeof(int16_t));
                }
                esp_codec_dev_write(s_codec, s_stereo, AUDIO_CHUNK_FRAMES * 2 * sizeof(int16_t));

                audio_cmd_t next;
                if (xQueueReceive(s_queue, &next, 0) == pdTRUE) {
                    if (next.type == AUDIO_CMD_STOP) {
                        stopped = true;
                        break;
                    } else if (next.type == AUDIO_CMD_PLAY) {
                        cmd = next;
                        preempted = true;
                        break;
                    }
                }
            }

            if (stopped) {
                /* 1 silent frame to flush DMA cleanly before muting/suspending */
                memset(s_stereo, 0, sizeof(s_stereo));
                esp_codec_dev_write(s_codec, s_stereo, sizeof(s_stereo));
                chick_sfx_stop(&s_syn);
                audio_hw_suspend();
                break;
            }
            if (preempted) {
                continue;
            }
            /* Flush DMA with one silent frame so no residual tail repeats during idle wait */
            memset(s_stereo, 0, sizeof(s_stereo));
            esp_codec_dev_write(s_codec, s_stereo, sizeof(s_stereo));
            break;
        }
    }
}

esp_err_t watch_audio_init(void)
{
    if (s_queue && s_task) return ESP_OK;

    nvs_handle_t nvs;
    if (nvs_open(AUDIO_NVS_NS, NVS_READONLY, &nvs) == ESP_OK) {
        uint8_t en = WATCH_AUDIO_DEFAULT_ENABLED ? 1u : 0u;
        uint8_t vol = WATCH_AUDIO_DEFAULT_VOLUME;
        if (nvs_get_u8(nvs, "enabled", &en) == ESP_OK && en <= 1u) {
            atomic_store(&s_enabled, en != 0u);
        }
        if (nvs_get_u8(nvs, "volume", &vol) == ESP_OK &&
            vol >= WATCH_AUDIO_MIN_VOLUME && vol <= WATCH_AUDIO_MAX_VOLUME) {
            atomic_store(&s_volume, vol);
        }
        nvs_close(nvs);
    }

    s_queue = xQueueCreate(4, sizeof(audio_cmd_t));
    if (!s_queue) return ESP_ERR_NO_MEM;

    BaseType_t ok = xTaskCreate(audio_worker_task, "watch_audio", 4608, NULL, 3, &s_task);
    if (ok != pdPASS) {
        vQueueDelete(s_queue);
        s_queue = NULL;
        s_task = NULL;
        return ESP_ERR_NO_MEM;
    }

    atomic_store(&s_ready, true);
    ESP_LOGI(TAG, "ready (enabled=%d, vol=%u%%, lazy hw init)",
             (int)atomic_load(&s_enabled), (unsigned)atomic_load(&s_volume));
    return ESP_OK;
}

static void enqueue_cmd(audio_cmd_t cmd)
{
    if (!s_queue) return;
    if (xQueueSend(s_queue, &cmd, 0) != pdTRUE) {
        /* Queue full: drop oldest pending command so newest tap/stop always wins */
        audio_cmd_t dropped;
        xQueueReceive(s_queue, &dropped, 0);
        xQueueSend(s_queue, &cmd, 0);
    }
}

void watch_audio_play(chick_sfx_id_t id, uint8_t param, uint32_t seed)
{
    if (id <= CHICK_SFX_NONE || id >= CHICK_SFX_COUNT) return;
    if (!atomic_load(&s_ready) || !atomic_load(&s_enabled) || atomic_load(&s_night_quiet)) return;
    audio_cmd_t cmd = { .type = AUDIO_CMD_PLAY, .id = id, .param = param, .seed = seed };
    enqueue_cmd(cmd);
}

void watch_audio_play_preview(void)
{
    if (!atomic_load(&s_ready) || !atomic_load(&s_enabled)) return;
    audio_cmd_t cmd = { .type = AUDIO_CMD_PLAY, .id = CHICK_SFX_TEST_TONE, .param = 0, .seed = 0x5EED1234u };
    enqueue_cmd(cmd);
}

void watch_audio_stop(void)
{
    if (!atomic_load(&s_ready)) return;
    audio_cmd_t cmd = { .type = AUDIO_CMD_STOP };
    enqueue_cmd(cmd);
}

void watch_audio_set_night_quiet(bool quiet)
{
    bool prev = atomic_exchange(&s_night_quiet, quiet);
    if (quiet && !prev) {
        watch_audio_stop();
    }
}

bool watch_audio_is_enabled(void) { return atomic_load(&s_enabled); }
uint8_t watch_audio_get_volume(void) { return (uint8_t)atomic_load(&s_volume); }
bool watch_audio_is_ready(void) { return atomic_load(&s_ready) && !s_hw_failed; }

esp_err_t watch_audio_set_enabled(bool enabled)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(AUDIO_NVS_NS, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_u8(nvs, "enabled", enabled ? 1u : 0u);
        if (err == ESP_OK) err = nvs_commit(nvs);
        nvs_close(nvs);
    }
    if (err != ESP_OK) return err;
    atomic_store(&s_enabled, enabled);
    if (!enabled) watch_audio_stop();
    return ESP_OK;
}

esp_err_t watch_audio_set_volume(uint8_t volume, bool persist)
{
    if (volume < WATCH_AUDIO_MIN_VOLUME) volume = WATCH_AUDIO_MIN_VOLUME;
    if (volume > WATCH_AUDIO_MAX_VOLUME) volume = WATCH_AUDIO_MAX_VOLUME;
    if (persist) {
        nvs_handle_t nvs;
        esp_err_t err = nvs_open(AUDIO_NVS_NS, NVS_READWRITE, &nvs);
        if (err == ESP_OK) {
            err = nvs_set_u8(nvs, "volume", volume);
            if (err == ESP_OK) err = nvs_commit(nvs);
            nvs_close(nvs);
        }
        if (err != ESP_OK) return err;
    }
    atomic_store(&s_volume, volume);
    return ESP_OK;
}
