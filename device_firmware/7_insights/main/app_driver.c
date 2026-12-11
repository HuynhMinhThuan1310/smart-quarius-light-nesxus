/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>
#include <stdint.h>
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "driver/rmt_tx.h"
#include "iot_button.h"

#include <esp_rmaker_utils.h>
#include "esp_rmaker_core.h"
#include "esp_rmaker_standard_types.h"
#include "esp_rmaker_standard_params.h"
#include "esp_diagnostics.h"
#include "esp_diagnostics_variables.h"

#include DEVELOPMENT_BOARD
#include "app_priv.h"

#define TAG "app_driver"

#define REBOOT_DELAY        2
#define WS2812_RMT_RES_HZ   10000000

static bool g_output_state = DEFAULT_POWER;
static uint16_t g_hue = DEFAULT_HUE;
static uint16_t g_saturation = DEFAULT_SATURATION;
static uint16_t g_brightness = DEFAULT_BRIGHTNESS;

static rmt_channel_handle_t s_led_chan = NULL;
static rmt_encoder_handle_t s_led_encoder = NULL;

static void hsv_to_rgb(uint16_t h, uint16_t s, uint16_t v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    h %= 360;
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

/* Gamma 2.2 correction table so WS2812 LED colors (especially Orange/Purple) match the phone color wheel */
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

static esp_err_t ws2812_update(void)
{
    if (!s_led_chan || !s_led_encoder) {
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t r = 0, g = 0, b = 0;
    if (g_output_state) {
        hsv_to_rgb(g_hue, g_saturation, g_brightness, &r, &g, &b);
        r = s_gamma8[r];
        g = s_gamma8[g];
        b = s_gamma8[b];
    }

    /* WS2812 expects GRB byte order */
    uint8_t grb[3] = { g, r, b };
    rmt_transmit_config_t tx_cfg = {
        .loop_count = 0,
    };
    ESP_ERROR_CHECK(rmt_transmit(s_led_chan, s_led_encoder, grb, sizeof(grb), &tx_cfg));
    return rmt_tx_wait_all_done(s_led_chan, portMAX_DELAY);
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
        .bit0 = {
            .level0 = 1,
            .duration0 = 3,
            .level1 = 0,
            .duration1 = 9,
        },
        .bit1 = {
            .level0 = 1,
            .duration0 = 9,
            .level1 = 0,
            .duration1 = 3,
        },
        .flags.msb_first = 1,
    };
    ESP_ERROR_CHECK(rmt_new_bytes_encoder(&bytes_enc_cfg, &s_led_encoder));
    ESP_ERROR_CHECK(rmt_enable(s_led_chan));
    return ws2812_update();
}

static void push_btn_cb(void *arg)
{
    bool next_state = !g_output_state;
    ESP_DIAG_EVENT(TAG, "Button pressed -> Light %s", next_state ? "ON" : "OFF");
    app_driver_set_state(next_state);
    if (light_device) {
        esp_rmaker_param_update_and_report(
            esp_rmaker_device_get_param_by_type(light_device, ESP_RMAKER_PARAM_POWER),
            esp_rmaker_bool(next_state));
    }
}

static void factory_reset_trigger(void *arg)
{
    ESP_DIAG_EVENT(TAG, "Factory reset triggered by button");
    esp_rmaker_factory_reset(0, REBOOT_DELAY);
}

void app_driver_init()
{
    /* Configure push button */
    button_config_t btn_cfg = {
        .type = BUTTON_TYPE_GPIO,
        .gpio_button_config = {
            .gpio_num     = LIGHT_BUTTON_GPIO,
            .active_level = LIGHT_BUTTON_ACTIVE_LEVEL,
        },
    };
    button_handle_t btn_handle = iot_button_create(&btn_cfg);
    if (btn_handle) {
        /* Register a callback for a button short press event */
        iot_button_register_cb(btn_handle, BUTTON_SINGLE_CLICK, push_btn_cb);
        /* Register a callback for a button long press event */
        iot_button_register_cb(btn_handle, BUTTON_LONG_PRESS_START, factory_reset_trigger);
    }

    /**
     * @brief Onboard WS2812 RGB LED initialization (GPIO 8)
     */
    ESP_ERROR_CHECK(ws2812_init());
    app_light_set_power(DEFAULT_POWER);
}

int app_driver_set_state(bool state)
{
    if (g_output_state != state) {
        g_output_state = state;
        if (g_output_state) {
            ESP_LOGI(TAG, "Light ON");
            app_light_set_power(true);
        } else {
            ESP_LOGI(TAG, "Light OFF");
            app_light_set_power(false);
        }
    }
    return ESP_OK;
}

bool app_driver_get_state(void)
{
    return g_output_state;
}

esp_err_t app_light_set_power(bool power)
{
    g_output_state = power;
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
    return ws2812_update();
}

esp_err_t app_light_set(uint32_t hue, uint32_t saturation, uint32_t brightness)
{
    g_hue = hue;
    g_saturation = saturation;
    g_brightness = brightness;
    return ws2812_update();
}

esp_err_t app_light_set_brightness(uint16_t brightness)
{
    g_brightness = brightness;
    return ws2812_update();
}

esp_err_t app_light_set_hue(uint16_t hue)
{
    g_hue = hue;
    return ws2812_update();
}

esp_err_t app_light_set_saturation(uint16_t saturation)
{
    g_saturation = saturation;
    return ws2812_update();
}
