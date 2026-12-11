/*
   Driver dieu khien Den va Xu ly Nut nhan (Single click + Hold 8s Reset Wi-Fi)
*/

#include <stdio.h>
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"

#include "iot_button.h"
#include "light_driver.h"
#include "wifi_provisioning/manager.h"

#include DEVELOPMENT_BOARD
#include "app_priv.h"

#define TAG "app_driver"

static bool g_output_state = true;
static TimerHandle_t g_reset_timer = NULL;

/* Callback khi bấm nút đơn 1 lần: Đảo trạng thái Đèn */
static void push_btn_cb(void *arg)
{
    app_driver_set_state(!g_output_state);
}

/* Callback khi giữ nút đủ 8 giây: Xóa Wi-Fi và khởi động lại để hiện mã QR */
static void reset_timer_cb(TimerHandle_t xTimer)
{
    ESP_LOGW(TAG, "=================================================");
    ESP_LOGW(TAG, " DA GIU NUT 8 GIAY -> XOA WI-FI & RESET CHIP...");
    ESP_LOGW(TAG, "=================================================");

    // Nháy đèn 2 lần báo hiệu
    light_driver_set_switch(false);
    vTaskDelay(pdMS_TO_TICKS(150));
    light_driver_set_switch(true);
    vTaskDelay(pdMS_TO_TICKS(150));
    light_driver_set_switch(false);

    // Xóa cấu hình Wi-Fi trong Flash
    wifi_prov_mgr_reset_provisioning();
    esp_wifi_restore();

    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart(); // Khởi động lại -> tự động phát lại SoftAP và in mã QR!
}

static void btn_press_down_cb(void *arg)
{
    if (g_reset_timer) {
        xTimerStart(g_reset_timer, 0);
    }
}

static void btn_press_up_cb(void *arg)
{
    if (g_reset_timer) {
        xTimerStop(g_reset_timer, 0);
    }
}

void app_driver_init(void)
{
    // Tạo bộ đếm thời gian 8 giây
    g_reset_timer = xTimerCreate("reset_timer", pdMS_TO_TICKS(8000), pdFALSE, NULL, reset_timer_cb);

    // Cấu hình nút nhấn BOOT (GPIO 9)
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
        iot_button_register_cb(btn_handle, BUTTON_PRESS_DOWN, btn_press_down_cb);
        iot_button_register_cb(btn_handle, BUTTON_PRESS_UP, btn_press_up_cb);
    }

    // Khởi tạo Driver đèn
    light_driver_config_t driver_config = {
        .gpio_red        = LIGHT_GPIO_RED,
        .gpio_green      = LIGHT_GPIO_GREEN,
        .gpio_blue       = LIGHT_GPIO_BLUE,
        .gpio_cold       = LIGHT_GPIO_COLD,
        .gpio_warm       = LIGHT_GPIO_WARM,
        .fade_period_ms  = LIGHT_FADE_PERIOD_MS,
        .blink_period_ms = LIGHT_BLINK_PERIOD_MS,
        .freq_hz         = LIGHT_FREQ_HZ,
        .clk_cfg         = LEDC_USE_APB_CLK,
        .duty_resolution = LEDC_TIMER_11_BIT,
    };
    ESP_ERROR_CHECK(light_driver_init(&driver_config));
    light_driver_set_switch(true);
}

int IRAM_ATTR app_driver_set_state(bool state)
{
    if (g_output_state != state) {
        g_output_state = state;
        if (g_output_state) {
            ESP_LOGI(TAG, "Light ON");
            light_driver_set_switch(true);
        } else {
            ESP_LOGI(TAG, "Light OFF");
            light_driver_set_switch(false);
        }
    }
    return ESP_OK;
}

bool app_driver_get_state(void)
{
    return g_output_state;
}