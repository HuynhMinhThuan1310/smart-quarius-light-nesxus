/*
   Smart Aquarium Light Driver (5050 12V 4-Wire RGB PWM + Onboard WS2812 Mirror)
   - LEDC PWM 5 kHz, 10-bit resolution on GPIO 3 (R), GPIO 4 (G), GPIO 5 (B)
   - Hardware Smooth Fade (1200ms on ON/OFF & mode switches) to prevent fish stress
   - Gamma 2.2 correction for accurate RGB spectrum
   - Slow Breathing Indicator during BLE Provisioning (Blue) & Wi-Fi Connecting (Cyan)
   - NVS Power-Loss Memory (restores exact state after power outage)
   - Aquarium Spectrum Modes + Auto 24h Circadian Cycle + Photoperiod Algae Guard
*/

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "esp_log.h"
#include "nvs.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "driver/ledc.h"
#include "driver/rmt_tx.h"
#include "iot_button.h"

#include <esp_rmaker_utils.h>
#include "esp_rmaker_core.h"
#include "esp_rmaker_standard_types.h"
#include "esp_rmaker_standard_params.h"
#include "esp_diagnostics.h"
#include "esp_diagnostics_metrics.h"
#include "esp_diagnostics_variables.h"

#include DEVELOPMENT_BOARD
#include "app_priv.h"

#define TAG "aqua_driver"

#define REBOOT_DELAY            2
#define WS2812_RMT_RES_HZ       10000000
#define AQUA_NVS_NAMESPACE      "aqua_cfg"

/* 5050 12V RGB LEDC PWM Config (GPIO 3=R, GPIO 4=G, GPIO 5=B) */
#define AQUA_LEDC_MODE          LEDC_LOW_SPEED_MODE
#define AQUA_LEDC_TIMER         LEDC_TIMER_0
#define AQUA_LEDC_DUTY_RES      LEDC_TIMER_10_BIT
#define AQUA_LEDC_MAX_DUTY      1023
#define AQUA_LEDC_CH_RED        LEDC_CHANNEL_0
#define AQUA_LEDC_CH_GREEN      LEDC_CHANNEL_1
#define AQUA_LEDC_CH_BLUE       LEDC_CHANNEL_2

#define AQUA_FADE_SMOOTH_MS     1200
#define AQUA_FADE_FAST_MS       120
#define AQUA_ALGAE_LIMIT_MIN    480  /* 8 hours/day algae bloom alert threshold */

static bool g_output_state = DEFAULT_POWER;
static uint16_t g_hue = DEFAULT_HUE;
static uint16_t g_saturation = DEFAULT_SATURATION;
static uint16_t g_brightness = DEFAULT_BRIGHTNESS;
static char g_aqua_mode[24] = AQUA_MODE_DAYLIGHT;
static bool g_auto_cycle = false;
static int g_last_cycle_phase = -1;

/* Daily photoperiod tracker (anti-algae guard) */
static uint32_t g_on_seconds_today = 0;
static int g_last_day_of_year = -1;
static bool g_algae_alert_sent = false;

/* Network breathing indicator task */
static volatile aqua_net_indicator_t g_net_ind_state = AQUA_NET_IND_NONE;
static TaskHandle_t s_net_ind_task = NULL;

static rmt_channel_handle_t s_led_chan = NULL;
static rmt_encoder_handle_t s_led_encoder = NULL;
static bool s_ledc_ready = false;

/* Gamma 2.2 correction table for accurate 5050 RGB & WS2812 color perception */
static const uint8_t s_gamma8[256] = {
      0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
      0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  1,  1,  1,
      1,  1,  1,  1,  1,  1,  1,  1,  1,  2,  2,  2,  2,  2,  2,  2,
      2,  3,  3,  3,  3,  3,  3,  3,  4,  4,  4,  4,  4,  5,  5,  5,
      5,  6,  6,  6,  6,  7,  7,  7,  7,  8,  8,  8,  9,  9,  9, 10,
     10, 10, 11, 11, 11, 12, 12, 13, 13, 13, 14, 14, 15, 15, 16, 16,
     17, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 24, 24, 25,
     25, 26, 27, 27, 28, 29, 29, 30, 31, 32, 32, 33, 34, 35, 35, 36,
     37, 38, 39, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 50,
     51, 52, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 66, 67, 68,
     69, 70, 72, 73, 74, 75, 77, 78, 79, 81, 82, 83, 85, 86, 87, 89,
     90, 92, 93, 95, 96, 98, 99,101,102,104,105,107,109,110,112,114,
    115,117,119,120,122,124,126,127,129,131,133,135,137,138,140,142,
    144,146,148,150,152,154,156,158,160,162,164,167,169,171,173,175,
    177,180,182,184,186,189,191,193,196,198,200,203,205,208,210,213,
    215,218,220,223,225,228,231,233,236,239,241,244,247,249,252,255
};

static void hsv_to_rgb(uint16_t h, uint16_t s, uint16_t v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    h %= 360;
    if (s > 100) s = 100;
    if (v > 100) v = 100;

    uint32_t rgb_max = (v * 255) / 100;
    uint32_t rgb_min = rgb_max * (100 - s) / 100;

    uint32_t i = h / 60;
    uint32_t diff = h % 60;
    uint32_t rgb_adj = (rgb_max - rgb_min) * diff / 60;

    switch (i) {
    case 0:
        *r = rgb_max;
        *g = rgb_min + rgb_adj;
        *b = rgb_min;
        break;
    case 1:
        *r = rgb_max - rgb_adj;
        *g = rgb_max;
        *b = rgb_min;
        break;
    case 2:
        *r = rgb_min;
        *g = rgb_max;
        *b = rgb_min + rgb_adj;
        break;
    case 3:
        *r = rgb_min;
        *g = rgb_max - rgb_adj;
        *b = rgb_max;
        break;
    case 4:
        *r = rgb_min + rgb_adj;
        *g = rgb_min;
        *b = rgb_max;
        break;
    default:
        *r = rgb_max;
        *g = rgb_min;
        *b = rgb_max - rgb_adj;
        break;
    }
}

/* ==================== NVS Power-Loss Memory ==================== */
static void aqua_nvs_save(void)
{
    nvs_handle_t handle;
    if (nvs_open(AQUA_NVS_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK) {
        nvs_set_u8(handle, "power", g_output_state ? 1 : 0);
        nvs_set_u16(handle, "hue", g_hue);
        nvs_set_u16(handle, "sat", g_saturation);
        nvs_set_u16(handle, "bright", g_brightness);
        nvs_set_u8(handle, "auto24", g_auto_cycle ? 1 : 0);
        nvs_set_str(handle, "mode", g_aqua_mode);
        nvs_commit(handle);
        nvs_close(handle);
    }
}

static void aqua_nvs_load(void)
{
    nvs_handle_t handle;
    if (nvs_open(AQUA_NVS_NAMESPACE, NVS_READONLY, &handle) == ESP_OK) {
        uint8_t u8_val = 0;
        uint16_t u16_val = 0;
        size_t str_len = sizeof(g_aqua_mode);

        if (nvs_get_u8(handle, "power", &u8_val) == ESP_OK) g_output_state = (u8_val != 0);
        if (nvs_get_u16(handle, "hue", &u16_val) == ESP_OK) g_hue = u16_val;
        if (nvs_get_u16(handle, "sat", &u16_val) == ESP_OK) g_saturation = u16_val;
        if (nvs_get_u16(handle, "bright", &u16_val) == ESP_OK) g_brightness = u16_val;
        if (nvs_get_u8(handle, "auto24", &u8_val) == ESP_OK) g_auto_cycle = (u8_val != 0);
        nvs_get_str(handle, "mode", g_aqua_mode, &str_len);
        nvs_close(handle);

        ESP_LOGI(TAG, "Restored from NVS: Power=%d Mode=%s H=%d S=%d B=%d Auto24h=%d",
                 g_output_state, g_aqua_mode, g_hue, g_saturation, g_brightness, g_auto_cycle);
    }
}

/* ==================== Hardware Output Drivers ==================== */
static void ledc_5050_init(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode       = AQUA_LEDC_MODE,
        .duty_resolution  = AQUA_LEDC_DUTY_RES,
        .timer_num        = AQUA_LEDC_TIMER,
        .freq_hz          = LIGHT_FREQ_HZ,
        .clk_cfg          = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    const int gpios[3] = { LIGHT_GPIO_RED, LIGHT_GPIO_GREEN, LIGHT_GPIO_BLUE };
    const ledc_channel_t chs[3] = { AQUA_LEDC_CH_RED, AQUA_LEDC_CH_GREEN, AQUA_LEDC_CH_BLUE };

    for (int i = 0; i < 3; i++) {
        ledc_channel_config_t ch_cfg = {
            .gpio_num       = gpios[i],
            .speed_mode     = AQUA_LEDC_MODE,
            .channel        = chs[i],
            .intr_type      = LEDC_INTR_DISABLE,
            .timer_sel      = AQUA_LEDC_TIMER,
            .duty           = 0,
            .hpoint         = 0,
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
    }

    ESP_ERROR_CHECK(ledc_fade_func_install(0));
    s_ledc_ready = true;
    ESP_LOGI(TAG, "5050 12V RGB LEDC PWM initialized (R=GPIO%d, G=GPIO%d, B=GPIO%d, %d Hz)",
             LIGHT_GPIO_RED, LIGHT_GPIO_GREEN, LIGHT_GPIO_BLUE, LIGHT_FREQ_HZ);
}

static esp_err_t ws2812_init(void)
{
    rmt_tx_channel_config_t tx_chan_cfg = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .gpio_num = LIGHT_GPIO_WS2812,
        .mem_block_symbols = 64,
        .resolution_hz = WS2812_RMT_RES_HZ,
        .trans_queue_depth = 4,
    };
    ESP_ERROR_CHECK(rmt_new_tx_channel(&tx_chan_cfg, &s_led_chan));

    rmt_bytes_encoder_config_t bytes_enc_cfg = {
        .bit0 = { .level0 = 1, .duration0 = 3, .level1 = 0, .duration1 = 9 },
        .bit1 = { .level0 = 1, .duration0 = 9, .level1 = 0, .duration1 = 3 },
        .flags.msb_first = 1,
    };
    ESP_ERROR_CHECK(rmt_new_bytes_encoder(&bytes_enc_cfg, &s_led_encoder));
    ESP_ERROR_CHECK(rmt_enable(s_led_chan));
    return ESP_OK;
}

static void hardware_write_rgb(uint8_t r, uint8_t g, uint8_t b, int fade_ms)
{
    /* 1. Drive 5050 12V 4-Wire RGB Strip via LEDC PWM */
    if (s_ledc_ready) {
        uint32_t duty_r = ((uint32_t)r * AQUA_LEDC_MAX_DUTY) / 255;
        uint32_t duty_g = ((uint32_t)g * AQUA_LEDC_MAX_DUTY) / 255;
        uint32_t duty_b = ((uint32_t)b * AQUA_LEDC_MAX_DUTY) / 255;

        if (fade_ms > 0) {
            ledc_set_fade_with_time(AQUA_LEDC_MODE, AQUA_LEDC_CH_RED, duty_r, fade_ms);
            ledc_set_fade_with_time(AQUA_LEDC_MODE, AQUA_LEDC_CH_GREEN, duty_g, fade_ms);
            ledc_set_fade_with_time(AQUA_LEDC_MODE, AQUA_LEDC_CH_BLUE, duty_b, fade_ms);
            ledc_fade_start(AQUA_LEDC_MODE, AQUA_LEDC_CH_RED, LEDC_FADE_NO_WAIT);
            ledc_fade_start(AQUA_LEDC_MODE, AQUA_LEDC_CH_GREEN, LEDC_FADE_NO_WAIT);
            ledc_fade_start(AQUA_LEDC_MODE, AQUA_LEDC_CH_BLUE, LEDC_FADE_NO_WAIT);
        } else {
            ledc_set_duty(AQUA_LEDC_MODE, AQUA_LEDC_CH_RED, duty_r);
            ledc_set_duty(AQUA_LEDC_MODE, AQUA_LEDC_CH_GREEN, duty_g);
            ledc_set_duty(AQUA_LEDC_MODE, AQUA_LEDC_CH_BLUE, duty_b);
            ledc_update_duty(AQUA_LEDC_MODE, AQUA_LEDC_CH_RED);
            ledc_update_duty(AQUA_LEDC_MODE, AQUA_LEDC_CH_GREEN);
            ledc_update_duty(AQUA_LEDC_MODE, AQUA_LEDC_CH_BLUE);
        }
    }

    /* 2. Mirror same color to onboard WS2812 (GPIO 8) */
    if (s_led_chan && s_led_encoder) {
        uint8_t grb[3] = { g, r, b };
        rmt_transmit_config_t tx_cfg = { .loop_count = 0 };
        if (rmt_transmit(s_led_chan, s_led_encoder, grb, sizeof(grb), &tx_cfg) == ESP_OK) {
            rmt_tx_wait_all_done(s_led_chan, pdMS_TO_TICKS(50));
        }
    }
}

static esp_err_t aquarium_led_apply(int fade_ms)
{
    /* Do not overwrite LED while provisioning/connecting slow breathing is active */
    if (g_net_ind_state != AQUA_NET_IND_NONE) {
        return ESP_OK;
    }

    uint8_t r = 0, g = 0, b = 0;
    if (g_output_state) {
        hsv_to_rgb(g_hue, g_saturation, g_brightness, &r, &g, &b);
        r = s_gamma8[r];
        g = s_gamma8[g];
        b = s_gamma8[b];
    }

    hardware_write_rgb(r, g, b, fade_ms);
    return ESP_OK;
}

/* ==================== Slow Breathing Network Indicator ==================== */
static void net_indicator_task(void *arg)
{
    bool pulse_high = true;
    while (g_net_ind_state == AQUA_NET_IND_PROVISIONING || g_net_ind_state == AQUA_NET_IND_CONNECTING) {
        uint16_t ind_hue = (g_net_ind_state == AQUA_NET_IND_PROVISIONING) ? 230 : 185; /* Blue for BLE Prov, Cyan for Wi-Fi */
        uint16_t ind_bright = pulse_high ? 45 : 6;
        uint8_t r = 0, g = 0, b = 0;
        hsv_to_rgb(ind_hue, 100, ind_bright, &r, &g, &b);
        hardware_write_rgb(s_gamma8[r], s_gamma8[g], s_gamma8[b], 750);
        pulse_high = !pulse_high;
        vTaskDelay(pdMS_TO_TICKS(800));
    }

    if (g_net_ind_state == AQUA_NET_IND_CONNECTED_FLASH) {
        /* Gentle 1-pulse Emerald Green confirmation when Wi-Fi / Phone connected */
        uint8_t r = 0, g = 0, b = 0;
        hsv_to_rgb(145, 100, 60, &r, &g, &b);
        hardware_write_rgb(s_gamma8[r], s_gamma8[g], s_gamma8[b], 400);
        vTaskDelay(pdMS_TO_TICKS(600));
        g_net_ind_state = AQUA_NET_IND_NONE;
    }

    /* Smoothly restore user's saved aquarium lighting state */
    aquarium_led_apply(AQUA_FADE_SMOOTH_MS);
    s_net_ind_task = NULL;
    vTaskDelete(NULL);
}

void app_light_set_net_indicator(aqua_net_indicator_t state)
{
    g_net_ind_state = state;
    if (state == AQUA_NET_IND_PROVISIONING || state == AQUA_NET_IND_CONNECTING) {
        if (s_net_ind_task == NULL) {
            xTaskCreate(net_indicator_task, "net_ind", 2560, NULL, 3, &s_net_ind_task);
        }
    } else if (state == AQUA_NET_IND_CONNECTED_FLASH) {
        if (s_net_ind_task == NULL) {
            xTaskCreate(net_indicator_task, "net_ind", 2560, NULL, 3, &s_net_ind_task);
        }
    } else {
        /* AQUA_NET_IND_NONE */
        aquarium_led_apply(AQUA_FADE_SMOOTH_MS);
    }
}

static void report_light_params_to_cloud(void)
{
    if (!light_device) return;

    esp_rmaker_param_t *p = esp_rmaker_device_get_param_by_type(light_device, ESP_RMAKER_PARAM_POWER);
    if (p) esp_rmaker_param_update_and_report(p, esp_rmaker_bool(g_output_state));

    p = esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_BRIGHTNESS_NAME);
    if (p) esp_rmaker_param_update_and_report(p, esp_rmaker_int(g_brightness));

    p = esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_HUE_NAME);
    if (p) esp_rmaker_param_update_and_report(p, esp_rmaker_int(g_hue));

    p = esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_SATURATION_NAME);
    if (p) esp_rmaker_param_update_and_report(p, esp_rmaker_int(g_saturation));

    p = esp_rmaker_device_get_param_by_name(light_device, PARAM_AQUA_MODE);
    if (p) esp_rmaker_param_update_and_report(p, esp_rmaker_str(g_aqua_mode));
}

static void push_btn_cb(void *arg)
{
    bool next_state = !g_output_state;
    ESP_DIAG_EVENT(TAG, "Button pressed -> Aquarium Light %s", next_state ? "ON" : "OFF");
    app_driver_set_state(next_state);
    if (light_device) {
        esp_rmaker_param_t *p = esp_rmaker_device_get_param_by_type(light_device, ESP_RMAKER_PARAM_POWER);
        if (p) {
            esp_rmaker_param_update_and_report(p, esp_rmaker_bool(next_state));
        }
    }
}

static void factory_reset_trigger(void *arg)
{
    ESP_DIAG_EVENT(TAG, "Factory reset triggered by button");
    esp_rmaker_factory_reset(0, REBOOT_DELAY);
}

void app_driver_init(void)
{
    /* Load previous Aquarium Light state from NVS (Power-Loss Memory) */
    aqua_nvs_load();

    /* Configure push button (GPIO 9) */
    button_config_t btn_cfg = {
        .type = BUTTON_TYPE_GPIO,
        .gpio_button_config = {
            .gpio_num     = LIGHT_BUTTON_GPIO,
            .active_level = LIGHT_BUTTON_ACTIVE_LEVEL,
        },
    };
    button_handle_t btn_handle = iot_button_create(&btn_cfg);
    if (btn_handle) {
        iot_button_register_cb(btn_handle, BUTTON_SINGLE_CLICK, push_btn_cb);
        iot_button_register_cb(btn_handle, BUTTON_LONG_PRESS_START, factory_reset_trigger);
    }

    /* Initialize 5050 12V RGB LEDC PWM (GPIO 3, 4, 5) + Onboard WS2812 Mirror (GPIO 8) */
    ledc_5050_init();
    ESP_ERROR_CHECK(ws2812_init());
    app_light_set_power(g_output_state);
}

int app_driver_set_state(bool state)
{
    if (g_output_state != state) {
        g_output_state = state;
        ESP_LOGI(TAG, "Aquarium Light %s", g_output_state ? "ON" : "OFF");
        app_light_set_power(g_output_state);
    }
    return ESP_OK;
}

bool app_driver_get_state(void)
{
    return g_output_state;
}

uint16_t app_light_get_brightness(void) { return g_brightness; }
uint16_t app_light_get_hue(void) { return g_hue; }
uint16_t app_light_get_saturation(void) { return g_saturation; }

esp_err_t app_light_set_power(bool power)
{
    g_output_state = power;
    aqua_nvs_save();
    esp_diag_variable_add_bool("light_power", power);
    if (power) {
        app_pm_lock_acquire();
    } else {
        app_pm_lock_release();
    }
    if (light_device) {
        esp_rmaker_param_t *pm_param = esp_rmaker_device_get_param_by_name(light_device, "Power Mode");
        if (pm_param) {
            esp_rmaker_param_update_and_report(pm_param,
                esp_rmaker_str(power ? "Performance (80MHz)" : "Optimize (LightSleep)"));
        }
    }
    return aquarium_led_apply(AQUA_FADE_SMOOTH_MS);
}

esp_err_t app_light_set(uint32_t hue, uint32_t saturation, uint32_t brightness)
{
    g_hue = hue;
    g_saturation = saturation;
    g_brightness = brightness;
    aqua_nvs_save();
    return aquarium_led_apply(AQUA_FADE_SMOOTH_MS);
}

esp_err_t app_light_set_brightness(uint16_t brightness)
{
    g_brightness = brightness;
    aqua_nvs_save();
    return aquarium_led_apply(AQUA_FADE_FAST_MS);
}

esp_err_t app_light_set_hue(uint16_t hue)
{
    g_hue = hue;
    strncpy(g_aqua_mode, AQUA_MODE_CUSTOM, sizeof(g_aqua_mode) - 1);
    aqua_nvs_save();
    return aquarium_led_apply(AQUA_FADE_FAST_MS);
}

esp_err_t app_light_set_saturation(uint16_t saturation)
{
    g_saturation = saturation;
    aqua_nvs_save();
    return aquarium_led_apply(AQUA_FADE_FAST_MS);
}

esp_err_t app_light_set_mode(const char *mode_name)
{
    if (!mode_name) return ESP_ERR_INVALID_ARG;

    strncpy(g_aqua_mode, mode_name, sizeof(g_aqua_mode) - 1);
    g_aqua_mode[sizeof(g_aqua_mode) - 1] = '\0';

    if (strcmp(mode_name, AQUA_MODE_DAYLIGHT) == 0) {
        g_hue = 200; g_saturation = 12; g_brightness = 95;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_PLANT) == 0) {
        /* WRGB plant photosynthesis spectrum (Red + Blue peak) */
        g_hue = 310; g_saturation = 65; g_brightness = 90;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_SUNRISE) == 0) {
        g_hue = 24; g_saturation = 85; g_brightness = 55;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_MOONLIGHT) == 0) {
        g_hue = 225; g_saturation = 90; g_brightness = 15;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_MAINTENANCE) == 0) {
        /* 100% pure white for tank cleaning & fish health inspection */
        g_hue = 0; g_saturation = 0; g_brightness = 100;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_ACCLIMATION) == 0) {
        /* Gentle 35% low-stress spectrum for newly added fish/plants */
        g_hue = 195; g_saturation = 25; g_brightness = 35;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_FEEDING) == 0) {
        /* Gentle 2-pulse feeding cue so fish know it's feeding time */
        g_hue = 42; g_saturation = 45; g_brightness = 30;
        g_output_state = true;
        app_pm_lock_acquire();
        aquarium_led_apply(300);
        vTaskDelay(pdMS_TO_TICKS(350));
        g_brightness = 80;
        aqua_nvs_save();
        aquarium_led_apply(500);
    } else {
        strncpy(g_aqua_mode, AQUA_MODE_CUSTOM, sizeof(g_aqua_mode) - 1);
        aqua_nvs_save();
        aquarium_led_apply(AQUA_FADE_FAST_MS);
    }

    esp_diag_variable_add_str("aqua_mode", g_aqua_mode);
    ESP_DIAG_EVENT(TAG, "Aquarium Mode -> %s (H:%d S:%d B:%d)", g_aqua_mode, g_hue, g_saturation, g_brightness);
    ESP_LOGI(TAG, "Aquarium Mode set to %s (H=%d, S=%d, B=%d)", g_aqua_mode, g_hue, g_saturation, g_brightness);
    report_light_params_to_cloud();
    return ESP_OK;
}

const char *app_light_get_mode(void)
{
    return g_aqua_mode;
}

esp_err_t app_light_set_auto_cycle(bool enabled)
{
    g_auto_cycle = enabled;
    g_last_cycle_phase = -1;
    aqua_nvs_save();
    esp_diag_variable_add_bool("auto_cycle", enabled);
    ESP_DIAG_EVENT(TAG, "Auto 24h Cycle -> %s", enabled ? "ENABLED" : "DISABLED");
    ESP_LOGI(TAG, "Auto 24h Circadian Cycle %s", enabled ? "ENABLED" : "DISABLED");
    if (enabled) {
        app_aquarium_cycle_tick();
    }
    return ESP_OK;
}

bool app_light_get_auto_cycle(void)
{
    return g_auto_cycle;
}

void app_aquarium_cycle_tick(void)
{
    if (!g_auto_cycle) {
        return;
    }

    time_t now = 0;
    struct tm timeinfo = {0};
    time(&now);
    localtime_r(&now, &timeinfo);

    if (timeinfo.tm_year < (2020 - 1900)) {
        return;
    }

    int hour = timeinfo.tm_hour;
    int phase = 0;
    if (hour >= 6 && hour < 8) {
        phase = 1; /* Sunrise 06:00-08:00 */
    } else if (hour >= 8 && hour < 17) {
        phase = 2; /* Plant Growth 08:00-17:00 */
    } else if (hour >= 17 && hour < 19) {
        phase = 3; /* Sunset 17:00-19:00 */
    } else if (hour >= 19 && hour < 22) {
        phase = 4; /* Moonlight 19:00-22:00 */
    } else {
        phase = 0; /* Night Off + Light Sleep 22:00-06:00 */
    }

    if (phase == g_last_cycle_phase) {
        return;
    }
    g_last_cycle_phase = phase;

    ESP_LOGI(TAG, "Auto 24h Cycle [%02d:%02d] -> Phase %d", timeinfo.tm_hour, timeinfo.tm_min, phase);
    switch (phase) {
    case 1:
        app_light_set_mode(AQUA_MODE_SUNRISE);
        break;
    case 2:
        app_light_set_mode(AQUA_MODE_PLANT);
        break;
    case 3:
        app_light_set_mode(AQUA_MODE_SUNRISE);
        break;
    case 4:
        app_light_set_mode(AQUA_MODE_MOONLIGHT);
        break;
    default:
        ESP_DIAG_EVENT(TAG, "Auto 24h Night -> Light OFF (Light Sleep)");
        app_light_set_power(false);
        report_light_params_to_cloud();
        break;
    }
}

void app_aquarium_get_lighting_str(char *buf, size_t buf_len)
{
    uint32_t total_min = g_on_seconds_today / 60;
    uint32_t hrs = total_min / 60;
    uint32_t mins = total_min % 60;
    snprintf(buf, buf_len, "%luh %02lum / 8h%s",
             (unsigned long)hrs, (unsigned long)mins,
             (total_min >= AQUA_ALGAE_LIMIT_MIN) ? " (!)" : "");
}

void app_aquarium_photoperiod_tick(uint32_t elapsed_sec)
{
    time_t now = 0;
    struct tm timeinfo = {0};
    time(&now);
    localtime_r(&now, &timeinfo);

    if (timeinfo.tm_year >= (2020 - 1900)) {
        if (g_last_day_of_year != -1 && timeinfo.tm_yday != g_last_day_of_year) {
            g_on_seconds_today = 0;
            g_algae_alert_sent = false;
            ESP_LOGI(TAG, "New day detected: Photoperiod counter reset to 0");
        }
        g_last_day_of_year = timeinfo.tm_yday;
    }

    if (g_output_state && g_net_ind_state == AQUA_NET_IND_NONE) {
        g_on_seconds_today += elapsed_sec;
    }

    uint32_t total_min = g_on_seconds_today / 60;
    esp_diag_metrics_add_uint("light_min_today", total_min);

    if (total_min >= AQUA_ALGAE_LIMIT_MIN && !g_algae_alert_sent) {
        g_algae_alert_sent = true;
        ESP_LOGW(TAG, "Photoperiod alert: Light ON >= 8h today (Algae bloom risk)");
        ESP_DIAG_EVENT(TAG, "Algae Guard Alert: Light ON >= 8h today");
        esp_rmaker_raise_alert("Aquarium Light: Da chieu sang >8h hom nay (canh bao reu hai)!");
    }
}
