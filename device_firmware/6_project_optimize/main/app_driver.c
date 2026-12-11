#include <stdio.h>
#include <math.h>
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "iot_button.h"
#include "light_driver.h"
#include "led_strip.h"          /* Driver WS2812 chuẩn ESP-IDF v5 */

#include <esp_rmaker_utils.h>

#include DEVELOPMENT_BOARD
#include "app_priv.h"

#define TAG "app_driver"
#define REBOOT_DELAY 2

/* Chân LED RGB tích hợp trên ESP32-C3 DevKit (và dây Data dải LED ngoài nối vào GPIO 8) */
#ifndef ONBOARD_RGB_LED_GPIO
#define ONBOARD_RGB_LED_GPIO    8
#endif

/* Số lượng LED hỗ trợ (vừa cho LED onboard vừa cho dải LED ngoài) */
#ifndef STRIP_NUM_LEDS
#define STRIP_NUM_LEDS          60
#endif

/* Biến trạng thái màu hiện tại */
static bool g_power          = DEFAULT_POWER;
static uint16_t g_hue        = DEFAULT_HUE;         // 0 - 360
static uint16_t g_saturation = DEFAULT_SATURATION;  // 0 - 100
static uint16_t g_brightness = DEFAULT_BRIGHTNESS;  // 0 - 100

static led_strip_handle_t s_onboard_led = NULL;

/* Hàm chuyển đổi không gian màu HSV sang RGB */
static void hsv_to_rgb(uint16_t h, uint16_t s, uint16_t v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    float h_f = (float)h;
    float s_f = (float)s / 100.0f;
    float v_f = (float)v / 100.0f;

    float c = v_f * s_f;
    float x = c * (1.0f - fabsf(fmodf(h_f / 60.0f, 2.0f) - 1.0f));
    float m = v_f - c;

    float r_f = 0, g_f = 0, b_f = 0;
    if (h < 60) {
        r_f = c; g_f = x; b_f = 0;
    } else if (h < 120) {
        r_f = x; g_f = c; b_f = 0;
    } else if (h < 180) {
        r_f = 0; g_f = c; b_f = x;
    } else if (h < 240) {
        r_f = 0; g_f = x; b_f = c;
    } else if (h < 300) {
        r_f = x; g_f = 0; b_f = c;
    } else {
        r_f = c; g_f = 0; b_f = x;
    }

    *r = (uint8_t)((r_f + m) * 255.0f);
    *g = (uint8_t)((g_f + m) * 255.0f);
    *b = (uint8_t)((b_f + m) * 255.0f);
}

/* Cập nhật màu lên LED RGB onboard và dải LED WS2812 ngoài */
static void onboard_led_update(void)
{
    if (!s_onboard_led) {
        return;
    }

    if (g_power && g_brightness > 0) {
        uint8_t red = 0, green = 0, blue = 0;
        hsv_to_rgb(g_hue, g_saturation, g_brightness, &red, &green, &blue);
        for (int i = 0; i < STRIP_NUM_LEDS; i++) {
            led_strip_set_pixel(s_onboard_led, i, red, green, blue);
        }
        led_strip_refresh(s_onboard_led);
    } else {
        led_strip_clear(s_onboard_led);
    }
}

/* Khởi tạo LED RGB trên mạch ESP32-C3 qua RMT */
static void onboard_led_init(void)
{
    led_strip_config_t strip_config = {
        .strip_gpio_num = ONBOARD_RGB_LED_GPIO,
        .max_leds = STRIP_NUM_LEDS,
    };
    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };
    esp_err_t err = led_strip_new_rmt_device(&strip_config, &rmt_config, &s_onboard_led);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Initialized RGB LED on GPIO %d (Max LEDs: %d)", ONBOARD_RGB_LED_GPIO, STRIP_NUM_LEDS);
        onboard_led_update();
    } else {
        ESP_LOGE(TAG, "Failed to init RGB LED: %s", esp_err_to_name(err));
    }
}

static void push_btn_cb(void *arg)
{
    app_driver_set_state(!g_power);
}

static void factory_reset_trigger(void *arg)
{
    esp_rmaker_factory_reset(0, REBOOT_DELAY);
}

void app_driver_init(void)
{
    /* 1. Cấu hình nút nhấn BOOT (GPIO 9) */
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

    /* 2. Khởi tạo LED RGB (WS2812 trên GPIO 8) */
    onboard_led_init();

    /* 3. Khởi tạo PWM LED driver ngoài */
    light_driver_config_t driver_config = {
        .gpio_red        = LIGHT_GPIO_RED,
        .gpio_green      = LIGHT_GPIO_GREEN,
        .gpio_blue       = LIGHT_GPIO_BLUE,
        .gpio_cold       = LIGHT_GPIO_COLD,
        .gpio_warm       = LIGHT_GPIO_WARM,
        .fade_period_ms  = LIGHT_FADE_PERIOD_MS,
        .blink_period_ms = LIGHT_BLINK_PERIOD_MS,
        .freq_hz         = LIGHT_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
        .duty_resolution = LEDC_TIMER_11_BIT,
    };
    light_driver_init(&driver_config);
    app_light_set_power(DEFAULT_POWER);
}

int IRAM_ATTR app_driver_set_state(bool state)
{
    return app_light_set_power(state);
}

bool app_driver_get_state(void)
{
    return g_power;
}

esp_err_t app_light_set_power(bool power)
{
    g_power = power;
    if (power) {
        app_pm_lock_acquire();
    } else {
        app_pm_lock_release();
    }
    light_driver_set_switch(power);
    onboard_led_update();
    return ESP_OK;
}

esp_err_t app_light_set(uint32_t hue, uint32_t saturation, uint32_t brightness)
{
    g_hue = hue;
    g_saturation = saturation;
    g_brightness = brightness;
    light_driver_set_hsv(hue, saturation, brightness);
    onboard_led_update();
    return ESP_OK;
}

esp_err_t app_light_set_brightness(uint16_t brightness)
{
    g_brightness = brightness;
    light_driver_set_value(brightness);
    onboard_led_update();
    return ESP_OK;
}

esp_err_t app_light_set_hue(uint16_t hue)
{
    g_hue = hue;
    light_driver_set_hue(hue);
    onboard_led_update();
    return ESP_OK;
}

esp_err_t app_light_set_saturation(uint16_t saturation)
{
    g_saturation = saturation;
    light_driver_set_saturation(saturation);
    onboard_led_update();
    return ESP_OK;
}
