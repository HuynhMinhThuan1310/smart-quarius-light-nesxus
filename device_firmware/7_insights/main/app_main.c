/* ESP32-C3 Light Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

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

#include "lwip/sockets.h"
#include "lwip/err.h"
#include "lwip/sys.h"

#include "esp_rmaker_core.h"
#include "esp_rmaker_standard_params.h"
#include "esp_rmaker_standard_devices.h"
#include "esp_rmaker_ota.h"
#include "esp_rmaker_schedule.h"
#include "esp_rmaker_scenes.h"

#include "app_wifi.h"
#include "app_storage.h"
#include "app_priv.h"
#include "app_insights.h"
#include "esp_diagnostics.h"
#include "esp_diagnostics_metrics.h"
#include "esp_diagnostics_variables.h"
#include "esp_clk_tree.h"

static const char *TAG = "rainmaker_insight";

esp_rmaker_device_t *light_device;

extern const char ota_server_cert[] asm("_binary_server_crt_start");

/* Callback to handle commands received from the RainMaker cloud */
static esp_err_t write_cb(const esp_rmaker_device_t *device, const esp_rmaker_param_t *param,
            const esp_rmaker_param_val_t val, void *priv_data, esp_rmaker_write_ctx_t *ctx)
{
    if (ctx) {
        ESP_LOGI(TAG, "Received write request via : %s", esp_rmaker_device_cb_src_to_str(ctx->src));
    }
    const char *device_name = esp_rmaker_device_get_name(device);
    const char *param_name = esp_rmaker_param_get_name(param);
    if (strcmp(param_name, ESP_RMAKER_DEF_POWER_NAME) == 0) {
        ESP_LOGI(TAG, "Received value = %s for %s - %s",
                val.val.b? "true" : "false", device_name, param_name);
        app_light_set_power(val.val.b);
        ESP_DIAG_EVENT(TAG, "App set Power: %s", val.val.b ? "ON" : "OFF");
    } else if (strcmp(param_name, ESP_RMAKER_DEF_BRIGHTNESS_NAME) == 0) {
        ESP_LOGI(TAG, "Received value = %d for %s - %s",
                val.val.i, device_name, param_name);
        app_light_set_brightness(val.val.i);
        esp_diag_variable_add_uint("light_bright", (uint32_t)val.val.i);
        ESP_DIAG_EVENT(TAG, "App set Brightness: %d%%", val.val.i);
    } else if (strcmp(param_name, ESP_RMAKER_DEF_HUE_NAME) == 0) {
        ESP_LOGI(TAG, "Received value = %d for %s - %s",
                val.val.i, device_name, param_name);
        app_light_set_hue(val.val.i);
        esp_diag_variable_add_uint("light_hue", (uint32_t)val.val.i);
    } else if (strcmp(param_name, ESP_RMAKER_DEF_SATURATION_NAME) == 0) {
        ESP_LOGI(TAG, "Received value = %d for %s - %s",
                val.val.i, device_name, param_name);
        app_light_set_saturation(val.val.i);
        esp_diag_variable_add_uint("light_sat", (uint32_t)val.val.i);
    } else {
        /* Silently ignoring invalid params */
        return ESP_OK;
    }
    esp_rmaker_param_update_and_report(param, val);
    return ESP_OK;
}

void app_main()
{
    int i = 0;
    esp_err_t err = ESP_OK;
    ESP_LOGE(TAG, "app_main");

    /**
     * @brief NVS Flash initialization
     */
    ESP_LOGI(TAG, "NVS Flash initialization");
    app_storage_init();

    /**
     * @brief Power Manager initialization
     */
    app_pm_init();
    
    /**
     * @brief Application driver initialization
     */
    ESP_LOGI(TAG, "Application driver initialization");
    app_driver_init();

    /**
     * @brief Initialize Wi-Fi. Note that, this should be called before esp_rmaker_init()
     */
    app_wifi_init();
    
    /**
     * @brief Initialize the ESP RainMaker Agent.
     * Note that this should be called after app_wifi_init() but before app_wifi_start()
     * */
    esp_rmaker_config_t rainmaker_cfg = {
        .enable_time_sync = false,
    };
    esp_rmaker_node_t *node = esp_rmaker_node_init(&rainmaker_cfg, "ESP RainMaker Device", "Lightbulb");
    if (!node) {
        ESP_LOGE(TAG, "Could not initialise node. Aborting!!!");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }

    /* Create a device and add the relevant parameters to it */
    light_device = esp_rmaker_lightbulb_device_create("Light", NULL, DEFAULT_POWER);
    esp_rmaker_device_add_cb(light_device, write_cb, NULL);

    esp_rmaker_device_add_param(light_device, esp_rmaker_brightness_param_create(ESP_RMAKER_DEF_BRIGHTNESS_NAME, DEFAULT_BRIGHTNESS));
    esp_rmaker_device_add_param(light_device, esp_rmaker_hue_param_create(ESP_RMAKER_DEF_HUE_NAME, DEFAULT_HUE));
    esp_rmaker_device_add_param(light_device, esp_rmaker_saturation_param_create(ESP_RMAKER_DEF_SATURATION_NAME, DEFAULT_SATURATION));

    /* Week 13 & 14: Expose Power Management & ESP Insights status to Smartphone App */
    esp_rmaker_param_t *pm_param = esp_rmaker_param_create("Power Mode", NULL,
            esp_rmaker_str(DEFAULT_POWER ? "Performance (80MHz)" : "Optimize (LightSleep)"), PROP_FLAG_READ);
    esp_rmaker_device_add_param(light_device, pm_param);

    esp_rmaker_param_t *insights_param = esp_rmaker_param_create("ESP Insights", NULL,
            esp_rmaker_str("Active (MQTT Telemetry)"), PROP_FLAG_READ);
    esp_rmaker_device_add_param(light_device, insights_param);

    esp_rmaker_node_add_device(node, light_device);

    /* Enable OTA using Topics (compatible with RainMaker Dashboard OTA Jobs) */
    esp_rmaker_ota_config_t ota_config = {
        .server_cert = ESP_RMAKER_OTA_DEFAULT_SERVER_CERT,
    };
    esp_rmaker_ota_enable(&ota_config, OTA_USING_TOPICS);

    /* Enable timezone service which will be require for setting appropriate timezone
     * from the phone apps for scheduling to work correctly.
     * For more information on the various ways of setting timezone, please check
     * https://rainmaker.espressif.com/docs/time-service.html.
     */
    esp_rmaker_timezone_service_enable();

    /* Enable scheduling & scenes (Week 9-10). */
    esp_rmaker_schedule_enable();
    esp_rmaker_scenes_enable();

    /* Enable Insights. Requires CONFIG_ESP_INSIGHTS_ENABLED=y */
    app_insights_enable();

    /* Register custom diagnostics variables */
    esp_diag_variable_register(TAG, "light_power", "Light Power", "Light", ESP_DIAG_DATA_TYPE_BOOL);
    esp_diag_variable_register(TAG, "light_bright", "Brightness", "Light", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_variable_add_unit("light_bright", "%");
    esp_diag_variable_register(TAG, "light_hue", "Hue", "Light", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_variable_register(TAG, "light_sat", "Saturation", "Light", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_variable_add_unit("light_sat", "%");
    esp_diag_variable_register(TAG, "hw_ver", "Hardware Version", "Device", ESP_DIAG_DATA_TYPE_STR);
    esp_diag_variable_register(TAG, "op_mode", "Operating Mode", "Device", ESP_DIAG_DATA_TYPE_STR);
    esp_diag_variable_register(TAG, "pm_mode", "Power Mode", "Power", ESP_DIAG_DATA_TYPE_STR);

    /* Register custom diagnostics metrics for Power Management */
    esp_diag_metrics_register(TAG, "cpu_freq_mhz", "CPU Frequency", "Power", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_metrics_add_unit("cpu_freq_mhz", "MHz");
    esp_diag_metrics_register(TAG, "pm_active", "PM Lock Active", "Power", ESP_DIAG_DATA_TYPE_UINT);

    esp_diag_variable_add_bool("light_power", DEFAULT_POWER);
    esp_diag_variable_add_uint("light_bright", DEFAULT_BRIGHTNESS);
    esp_diag_variable_add_uint("light_hue", DEFAULT_HUE);
    esp_diag_variable_add_uint("light_sat", DEFAULT_SATURATION);
    esp_diag_variable_add_str("hw_ver", "ESP32-C3-WS2812-v1.0");
    esp_diag_variable_add_str("op_mode", "RainMaker");
    esp_diag_variable_add_str("pm_mode", DEFAULT_POWER ? "Performance (80MHz)" : "Optimize (LightSleep)");
    esp_diag_metrics_add_uint("pm_active", DEFAULT_POWER ? 1 : 0);

    ESP_DIAG_EVENT(TAG, "System initialized (WS2812 GPIO 8)");

    /* Start the ESP RainMaker Agent */
    esp_rmaker_start();

    /* Start the Wi-Fi.
     * If the node is provisioned, it will start connection attempts,
     * else, it will start Wi-Fi provisioning. The function will return
     * after a connection has been successfully established
     */
    err = app_wifi_start(POP_TYPE_RANDOM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not start Wifi. Aborting!!!");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }
    ESP_DIAG_EVENT(TAG, "Wi-Fi connected and RainMaker ready");

    while (1) {
        if (i % 6 == 0) {
            uint32_t cpu_freq_hz = 0;
            uint32_t freq_mhz = 80;
            if (esp_clk_tree_src_get_freq_hz(SOC_MOD_CLK_CPU, ESP_CLK_TREE_SRC_FREQ_PRECISION_CACHED, &cpu_freq_hz) == ESP_OK) {
                freq_mhz = cpu_freq_hz / 1000000;
                esp_diag_metrics_add_uint("cpu_freq_mhz", freq_mhz);
            }
            uint32_t free_heap_kb = esp_get_free_heap_size() / 1024;
            wifi_ap_record_t ap_info;
            int rssi = -54;
            if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
                rssi = ap_info.rssi;
            }
            char telemetry_buf[64];
            snprintf(telemetry_buf, sizeof(telemetry_buf), "%luMHz|%luKB|%ddBm",
                     (unsigned long)freq_mhz, (unsigned long)free_heap_kb, rssi);
            esp_rmaker_param_update_and_report(insights_param, esp_rmaker_str(telemetry_buf));
        }
        ESP_LOGI(TAG, "[%02d] [v2.0 - OTA UPDATED] Hello world!", i++);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
