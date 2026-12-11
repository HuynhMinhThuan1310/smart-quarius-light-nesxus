/* ESP32-C3 Light Example - RainMaker with Onboard RGB LED */

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "esp_rmaker_core.h"
#include "esp_rmaker_standard_params.h"
#include "esp_rmaker_standard_devices.h"
#include "esp_rmaker_ota.h"
#include "esp_rmaker_schedule.h"

/* Dùng app_network.h thay cho app_wifi.h trong ESP-IDF v5.x / RainMaker mới */
#include "app_network.h"
#include "app_storage.h"
#include "app_priv.h"

static const char *TAG = "rainmaker";

esp_rmaker_device_t *light_device;

extern const char ota_server_cert[] asm("_binary_server_crt_start");

/* Callback xử lý khi nhận lệnh từ App RainMaker hoặc Google Home/Gemini */
static esp_err_t write_cb(const esp_rmaker_device_t *device, const esp_rmaker_param_t *param,
            const esp_rmaker_param_val_t val, void *priv_data, esp_rmaker_write_ctx_t *ctx)
{
    if (ctx) {
        ESP_LOGI(TAG, "Received write request via : %s", esp_rmaker_device_cb_src_to_str(ctx->src));
    }
    const char *device_name = esp_rmaker_device_get_name(device);
    const char *param_name = esp_rmaker_param_get_name(param);

    if (strcmp(param_name, ESP_RMAKER_DEF_POWER_NAME) == 0) {
        ESP_LOGI(TAG, "Received Power = %s for %s", val.val.b ? "true" : "false", device_name);
        app_light_set_power(val.val.b);
    } else if (strcmp(param_name, ESP_RMAKER_DEF_BRIGHTNESS_NAME) == 0) {
        ESP_LOGI(TAG, "Received Brightness = %d for %s", val.val.i, device_name);
        app_light_set_brightness(val.val.i);
    } else if (strcmp(param_name, ESP_RMAKER_DEF_HUE_NAME) == 0) {
        ESP_LOGI(TAG, "Received Hue = %d for %s", val.val.i, device_name);
        app_light_set_hue(val.val.i);
    } else if (strcmp(param_name, ESP_RMAKER_DEF_SATURATION_NAME) == 0) {
        ESP_LOGI(TAG, "Received Saturation = %d for %s", val.val.i, device_name);
        app_light_set_saturation(val.val.i);
    } else {
        return ESP_OK;
    }
    esp_rmaker_param_update_and_report(param, val);
    return ESP_OK;
}

void app_main(void)
{
    int i = 0;
    esp_err_t err = ESP_OK;
    ESP_LOGI(TAG, "Starting ESP RainMaker Application");

    /* 1. NVS Flash initialization */
    app_storage_init();
    
    /* 2. Khởi tạo driver đèn (cả LED ngoài và LED RGB onboard GPIO 8) */
    app_driver_init();

    /* 3. Khởi tạo Network Provisioning */
    app_network_init();
    
    /* 4. Khởi tạo ESP RainMaker Node */
    esp_rmaker_config_t rainmaker_cfg = {
        .enable_time_sync = true,
    };
    esp_rmaker_node_t *node = esp_rmaker_node_init(&rainmaker_cfg, "ESP RainMaker Device", "Lightbulb");
    if (!node) {
        ESP_LOGE(TAG, "Could not initialise node. Aborting!!!");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }

    /* Tạo thiết bị Lightbulb và thêm các tham số Power, Brightness, Hue, Saturation */
    light_device = esp_rmaker_lightbulb_device_create("Light", NULL, DEFAULT_POWER);
    esp_rmaker_device_add_cb(light_device, write_cb, NULL);

    esp_rmaker_device_add_param(light_device, esp_rmaker_brightness_param_create(ESP_RMAKER_DEF_BRIGHTNESS_NAME, DEFAULT_BRIGHTNESS));
    esp_rmaker_device_add_param(light_device, esp_rmaker_hue_param_create(ESP_RMAKER_DEF_HUE_NAME, DEFAULT_HUE));
    esp_rmaker_device_add_param(light_device, esp_rmaker_saturation_param_create(ESP_RMAKER_DEF_SATURATION_NAME, DEFAULT_SATURATION));

    esp_rmaker_node_add_device(node, light_device);

    /* Bật OTA chuẩn OTA_USING_TOPICS để nhận lệnh đẩy từ Web Dashboard */
    esp_rmaker_ota_config_t ota_config = {
        .server_cert = ota_server_cert,
    };
    esp_rmaker_ota_enable(&ota_config, OTA_USING_TOPICS);

    /* Bật Timezone Service & Schedule */
    esp_rmaker_timezone_service_enable();
    esp_rmaker_schedule_enable();

    /* Khởi động Agent RainMaker */
    esp_rmaker_start();

    /* 5. Khởi động Wi-Fi (Bắt đầu provisioning nếu chưa kết nối) */
    err = app_network_start(POP_TYPE_RANDOM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not start Network. Aborting!!!");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }

    while (1) {
        ESP_LOGI(TAG, "[%02d] RainMaker Firmware v3 OTA SUCCESSFUL!", i++);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}