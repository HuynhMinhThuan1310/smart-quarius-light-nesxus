/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_wifi.h"
#include "esp_timer.h"
#include "esp_clk_tree.h"
#include "esp_diagnostics.h"
#include "esp_diagnostics_metrics.h"
#include "esp_diagnostics_variables.h"

#include "app_priv.h"

#if CONFIG_PM_ENABLE

#define LIGHT_EXAMPLE_MAX_CPU_FREQ_MHZ (80)
#define LIGHT_EXAMPLE_MIN_CPU_FREQ_MHZ (10)

static const char *TAG = "app-pm";
static bool g_pm_lock_acquired = false;
static esp_pm_lock_handle_t g_pm_apb_lock = NULL;

esp_err_t app_pm_init()
{
#if CONFIG_PM_ENABLE
    // Configure dynamic frequency scaling:
    // maximum and minimum frequencies are set in sdkconfig,
    // automatic light sleep is enabled if tickless idle support is enabled.
#if CONFIG_IDF_TARGET_ESP32
    esp_pm_config_esp32_t pm_config = {
#elif CONFIG_IDF_TARGET_ESP32S2
    esp_pm_config_esp32s2_t pm_config = {
#elif CONFIG_IDF_TARGET_ESP32C3
    esp_pm_config_esp32c3_t pm_config = {
#endif
            .max_freq_mhz = LIGHT_EXAMPLE_MAX_CPU_FREQ_MHZ,
            .min_freq_mhz = LIGHT_EXAMPLE_MIN_CPU_FREQ_MHZ,
#if CONFIG_FREERTOS_USE_TICKLESS_IDLE
            .light_sleep_enable = true
#endif
    };
    ESP_ERROR_CHECK( esp_pm_configure(&pm_config) );
#endif // CONFIG_PM_ENABLE

    if (g_pm_apb_lock == NULL) {
        if (esp_pm_lock_create(ESP_PM_APB_FREQ_MAX, 0, "l_apb", &g_pm_apb_lock) != ESP_OK) {
            ESP_LOGE(TAG, "esp pm lock l_apb create failed");
        }
    }

    return ESP_OK;
}

static void app_pm_print_stats(const char *reason)
{
    uint32_t cpu_freq_hz = 0;
    esp_clk_tree_src_get_freq_hz(SOC_MOD_CLK_CPU, ESP_CLK_TREE_SRC_FREQ_PRECISION_CACHED, &cpu_freq_hz);

    wifi_ps_type_t ps_type = WIFI_PS_NONE;
    esp_wifi_get_ps(&ps_type);
    const char *ps_str = (ps_type == WIFI_PS_NONE) ? "NONE" :
                         (ps_type == WIFI_PS_MIN_MODEM) ? "MIN_MODEM" : "MAX_MODEM";

    wifi_ap_record_t ap_info;
    int rssi = 0;
    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
        rssi = ap_info.rssi;
    }

    size_t free_heap = esp_get_free_heap_size();
    size_t min_heap = esp_get_minimum_free_heap_size();
    size_t largest_block = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    int64_t uptime_s = esp_timer_get_time() / 1000000;

    printf("\n================= [OPTIMIZATION & PM STATS: %s] =================\n", reason);
    printf("  * Power Mode       : %s\n", g_pm_lock_acquired ? "Performance (APB Lock 80MHz)" : "Optimize (DFS 10-80MHz + Light Sleep)");
    printf("  * CPU Frequency    : %lu MHz (Range: %d - %d MHz)\n", (unsigned long)(cpu_freq_hz / 1000000), LIGHT_EXAMPLE_MIN_CPU_FREQ_MHZ, LIGHT_EXAMPLE_MAX_CPU_FREQ_MHZ);
    printf("  * Wi-Fi Power Save : %s | RSSI: %d dBm\n", ps_str, rssi);
    printf("  * Free Heap RAM    : %u bytes (%u KB)\n", (unsigned)free_heap, (unsigned)(free_heap / 1024));
    printf("  * Min Free Heap    : %u bytes (%u KB)\n", (unsigned)min_heap, (unsigned)(min_heap / 1024));
    printf("  * Largest Free Blk : %u bytes (%u KB)\n", (unsigned)largest_block, (unsigned)(largest_block / 1024));
    printf("  * FreeRTOS Tasks   : %u | Uptime: %lld s\n", (unsigned)uxTaskGetNumberOfTasks(), (long long)uptime_s);
    printf("  * PM Locks Profile :\n");
    esp_pm_dump_locks(stdout);
    printf("==========================================================================\n\n");
}

esp_err_t app_pm_lock_acquire()
{
    if (!g_pm_lock_acquired) {
        ESP_ERROR_CHECK(esp_pm_lock_acquire(g_pm_apb_lock));
        g_pm_lock_acquired = true;
        esp_diag_variable_add_str("pm_mode", "Performance (80MHz)");
        esp_diag_metrics_add_uint("pm_active", 1);
        ESP_DIAG_EVENT(TAG, "Power mode -> Performance (80MHz)");
        app_pm_print_stats("LIGHT ON");
    } else {
        ESP_LOGI(TAG, "already acquire");
    }
    return ESP_OK;
}

esp_err_t app_pm_lock_release()
{
    if (g_pm_lock_acquired) {
        ESP_ERROR_CHECK(esp_pm_lock_release(g_pm_apb_lock));
        g_pm_lock_acquired = false;
        esp_diag_variable_add_str("pm_mode", "Optimize (LightSleep)");
        esp_diag_metrics_add_uint("pm_active", 0);
        ESP_DIAG_EVENT(TAG, "Power mode -> Optimize (LightSleep)");
        app_pm_print_stats("LIGHT OFF");
    } else {
        ESP_LOGI(TAG, "already release");
    }

    return ESP_OK;
}

#else

esp_err_t app_pm_init()
{
    return ESP_FAIL;
}

esp_err_t app_pm_lock_acquire()
{
    return ESP_FAIL;
}

esp_err_t app_pm_lock_release()
{
    return ESP_FAIL;
}

#endif // CONFIG_PM_ENABLE
