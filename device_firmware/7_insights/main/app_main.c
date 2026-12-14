/* ESP32-C3 Smart Aquarium Light (5050 12V RGB PWM + RainMaker + Local Control + OTA + PM + Insights)
 *
 * Complete PBL 5: Embedded Systems & IoT Firmware
 */

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "esp_system.h"
#include "esp_app_desc.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include <network_provisioning/manager.h>

#include "lwip/sockets.h"
#include "lwip/err.h"
#include "lwip/sys.h"

#include "esp_rmaker_core.h"
#include "esp_rmaker_standard_types.h"
#include "esp_rmaker_standard_params.h"
#include "esp_rmaker_standard_devices.h"
#include "esp_rmaker_ota.h"
#include "esp_rmaker_schedule.h"
#include "esp_rmaker_scenes.h"
#include "esp_rmaker_utils.h"

#include "app_wifi.h"
#include "app_storage.h"
#include "app_priv.h"
#include "app_insights.h"
#include "esp_diagnostics.h"
#include "esp_diagnostics_metrics.h"
#include "esp_diagnostics_variables.h"
#include "esp_clk_tree.h"

static const char *TAG = "smart_aquarium";

esp_rmaker_device_t *light_device;

/* 24/7 Network Self-Healing State (Backup DNS + Wi-Fi Watchdog + Post-OTA Init Guard) */
static bool s_wifi_has_ip = false;
static bool s_mqtt_connected = false;
static bool s_rmaker_started = false;
static int s_mqtt_down_sec = 0;
static int s_rmaker_stuck_sec = 0;

/* Configure backup public DNS (8.8.8.8 & 1.1.1.1) so router DNS stalls never block AWS MQTT */
static void aqua_apply_backup_dns(void)
{
    esp_netif_t *sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (!sta_netif) return;

    esp_netif_dns_info_t dns_backup = {0};
    dns_backup.ip.type = ESP_IPADDR_TYPE_V4;
    dns_backup.ip.u_addr.ip4.addr = ESP_IP4TOADDR(8, 8, 8, 8);
    esp_netif_set_dns_info(sta_netif, ESP_NETIF_DNS_BACKUP, &dns_backup);

    esp_netif_dns_info_t dns_fallback = {0};
    dns_fallback.ip.type = ESP_IPADDR_TYPE_V4;
    dns_fallback.ip.u_addr.ip4.addr = ESP_IP4TOADDR(1, 1, 1, 1);
    esp_netif_set_dns_info(sta_netif, ESP_NETIF_DNS_FALLBACK, &dns_fallback);
    ESP_LOGI(TAG, "24/7 DNS resilience enabled: Backup=8.8.8.8, Fallback=1.1.1.1");
}

static volatile bool s_is_provisioning = false;

/* Network, Provisioning & MQTT event handler:
 * - During BLE Provisioning or OTA: drives full 24-LED strip (GPIO 4) + onboard (GPIO 8) for clear user feedback
 * - During normal Wi-Fi drop/reconnect: drives ONLY onboard GPIO 8 so fish tank lighting is never disturbed */
static void aqua_net_event_handler(void *arg, esp_event_base_t event_base,
                                   int32_t event_id, void *event_data)
{
    if (event_base == NETWORK_PROV_EVENT) {
        if (event_id == NETWORK_PROV_START) {
            s_is_provisioning = true;
            ESP_LOGI(TAG, "BLE Provisioning active -> Full Strip Blue breathing indicator");
            app_light_set_net_indicator(AQUA_NET_IND_PROVISIONING);
        } else if (event_id == NETWORK_PROV_WIFI_CRED_RECV) {
            s_is_provisioning = true;
            ESP_LOGI(TAG, "Wi-Fi credentials received via BLE -> Full Strip Cyan chasing wave");
            app_light_set_net_indicator(AQUA_NET_IND_PROV_CONNECTING);
        } else if (event_id == NETWORK_PROV_WIFI_CRED_FAIL) {
            ESP_LOGW(TAG, "Wi-Fi provisioning failed -> Full Strip Red-Orange alert");
            app_light_set_net_indicator(AQUA_NET_IND_PROV_FAIL);
        } else if (event_id == NETWORK_PROV_END) {
            s_is_provisioning = false;
        }
    } else if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START || event_id == WIFI_EVENT_STA_DISCONNECTED) {
            s_wifi_has_ip = false;
            s_mqtt_connected = false;
            if (!s_is_provisioning) {
                app_light_set_net_indicator(AQUA_NET_IND_CONNECTING);
            }
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        s_wifi_has_ip = true;
        s_mqtt_down_sec = 0;
        aqua_apply_backup_dns();
        ESP_LOGI(TAG, "Wi-Fi connected -> Emerald confirmation pulse");
        app_light_set_net_indicator(AQUA_NET_IND_CONNECTED_FLASH);
        s_is_provisioning = false;
    } else if (event_base == RMAKER_COMMON_EVENT) {
        if (event_id == RMAKER_MQTT_EVENT_CONNECTED) {
            s_mqtt_connected = true;
            s_mqtt_down_sec = 0;
        } else if (event_id == RMAKER_MQTT_EVENT_DISCONNECTED) {
            s_mqtt_connected = false;
        }
    } else if (event_base == RMAKER_EVENT) {
        if (event_id == RMAKER_EVENT_STARTED) {
            s_rmaker_started = true;
            s_rmaker_stuck_sec = 0;
            ESP_LOGI(TAG, "RainMaker fully started (config reported + params MQTT ready) -> Emerald ready pulse");
            app_light_set_net_indicator(AQUA_NET_IND_CONNECTED_FLASH);
        }
    } else if (event_base == RMAKER_OTA_EVENT) {
        if (event_id == RMAKER_OTA_EVENT_STARTING || event_id == RMAKER_OTA_EVENT_IN_PROGRESS) {
            ESP_LOGI(TAG, "OTA update in progress -> Slow Violet breathing indicator");
            app_light_set_net_indicator(AQUA_NET_IND_OTA_UPDATING);
        } else if (event_id == RMAKER_OTA_EVENT_SUCCESSFUL) {
            ESP_LOGI(TAG, "OTA download complete -> Keeping Violet breathing until new firmware boots & is ready");
            app_light_set_net_indicator(AQUA_NET_IND_OTA_UPDATING);
        } else if (event_id == RMAKER_OTA_EVENT_FAILED || event_id == RMAKER_OTA_EVENT_REJECTED || event_id == RMAKER_OTA_EVENT_DELAYED) {
            ESP_LOGW(TAG, "OTA ended without update -> Restoring normal aquarium lighting");
            app_light_set_net_indicator(AQUA_NET_IND_NONE);
        }
    }
}

/* Callback to handle commands received from RainMaker Cloud or Local Control */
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
                val.val.b ? "true" : "false", device_name, param_name);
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
    } else if (strcmp(param_name, PARAM_AQUA_MODE) == 0) {
        ESP_LOGI(TAG, "Received value = %s for %s - %s",
                val.val.s ? val.val.s : "NULL", device_name, param_name);
        app_light_set_mode(val.val.s);
        return ESP_OK; /* app_light_set_mode already reports updated HSV & Mode */
    } else if (strcmp(param_name, PARAM_LIGHT_EFFECT) == 0) {
        ESP_LOGI(TAG, "Received value = %s for %s - %s",
                val.val.s ? val.val.s : "NULL", device_name, param_name);
        app_light_set_effect(val.val.s);
    } else if (strcmp(param_name, PARAM_DAILY_TIMER) == 0) {
        ESP_LOGI(TAG, "Received value = %s for %s - %s",
                val.val.s ? val.val.s : "NULL", device_name, param_name);
        app_light_set_daily_timer(val.val.s);
    } else if (strcmp(param_name, PARAM_AUTO_CYCLE) == 0) {
        ESP_LOGI(TAG, "Received value = %s for %s - %s",
                val.val.b ? "true" : "false", device_name, param_name);
        app_light_set_auto_cycle(val.val.b);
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
    ESP_LOGI(TAG, "Smart Aquarium Light starting...");

    /* 1. NVS Flash initialization */
    app_storage_init();

    /* 2. Power Manager initialization (DFS 10-80MHz + Light Sleep) */
    app_pm_init();

    /* 3. Application driver initialization (WS2812B Strip GPIO 4 + Onboard GPIO 8 + Buttons GPIO 5/6/9) */
    app_driver_init();

    /* 4. Initialize Wi-Fi before esp_rmaker_init() */
    app_wifi_init();

    /* Register onboard GPIO 8 status indicator, 24/7 MQTT watchdog & OTA Violet breathing listener */
    esp_event_handler_register(NETWORK_PROV_EVENT, ESP_EVENT_ANY_ID, &aqua_net_event_handler, NULL);
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &aqua_net_event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &aqua_net_event_handler, NULL);
    esp_event_handler_register(RMAKER_COMMON_EVENT, ESP_EVENT_ANY_ID, &aqua_net_event_handler, NULL);
    esp_event_handler_register(RMAKER_EVENT, ESP_EVENT_ANY_ID, &aqua_net_event_handler, NULL);
    esp_event_handler_register(RMAKER_OTA_EVENT, ESP_EVENT_ANY_ID, &aqua_net_event_handler, NULL);

    /* 5. Initialize ESP RainMaker Agent */
    esp_rmaker_config_t rainmaker_cfg = {
        .enable_time_sync = false,
    };
    esp_rmaker_node_t *node = esp_rmaker_node_init(&rainmaker_cfg, "Smart Aquarium Light", "Lightbulb");
    if (!node) {
        ESP_LOGE(TAG, "Could not initialise node. Aborting!!!");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }

    /* Create Aquarium Lightbulb device using NVS-restored state */
    light_device = esp_rmaker_lightbulb_device_create("Aquarium Light", NULL, app_driver_get_state());
    esp_rmaker_device_add_cb(light_device, write_cb, NULL);

    esp_rmaker_device_add_param(light_device, esp_rmaker_brightness_param_create(ESP_RMAKER_DEF_BRIGHTNESS_NAME, app_light_get_brightness()));
    esp_rmaker_device_add_param(light_device, esp_rmaker_hue_param_create(ESP_RMAKER_DEF_HUE_NAME, app_light_get_hue()));
    esp_rmaker_device_add_param(light_device, esp_rmaker_saturation_param_create(ESP_RMAKER_DEF_SATURATION_NAME, app_light_get_saturation()));

    /* Smart Aquarium Spectrum Mode (Dropdown) */
    static const char *valid_modes[] = {
        AQUA_MODE_DAYLIGHT,
        AQUA_MODE_PLANT,
        AQUA_MODE_SUNRISE,
        AQUA_MODE_MOONLIGHT,
        AQUA_MODE_FEEDING,
        AQUA_MODE_MAINTENANCE,
        AQUA_MODE_ACCLIMATION,
        AQUA_MODE_CUSTOM
    };
    esp_rmaker_param_t *mode_param = esp_rmaker_param_create(PARAM_AQUA_MODE, ESP_RMAKER_PARAM_MODE,
            esp_rmaker_str(app_light_get_mode()), PROP_FLAG_READ | PROP_FLAG_WRITE);
    esp_rmaker_param_add_ui_type(mode_param, ESP_RMAKER_UI_DROPDOWN);
    esp_rmaker_param_add_valid_str_list(mode_param, valid_modes, sizeof(valid_modes) / sizeof(valid_modes[0]));
    esp_rmaker_device_add_param(light_device, mode_param);

    /* Smart Aquarium Dynamic WS2812B Light Effect (Dropdown - 8 effects) */
    static const char *valid_effects[] = {
        AQUA_EFFECT_STATIC,
        AQUA_EFFECT_SHIMMER,
        AQUA_EFFECT_CLOUD,
        AQUA_EFFECT_STORM,
        AQUA_EFFECT_RAINBOW,
        AQUA_EFFECT_OCEAN,
        AQUA_EFFECT_SUNSET,
        AQUA_EFFECT_SPARKLE
    };
    esp_rmaker_param_t *effect_param = esp_rmaker_param_create(PARAM_LIGHT_EFFECT, ESP_RMAKER_PARAM_MODE,
            esp_rmaker_str(app_light_get_effect()), PROP_FLAG_READ | PROP_FLAG_WRITE);
    esp_rmaker_param_add_ui_type(effect_param, ESP_RMAKER_UI_DROPDOWN);
    esp_rmaker_param_add_valid_str_list(effect_param, valid_effects, sizeof(valid_effects) / sizeof(valid_effects[0]));
    esp_rmaker_device_add_param(light_device, effect_param);

    /* Smart Aquarium Auto 24h Circadian Cycle (Toggle) */
    esp_rmaker_param_t *cycle_param = esp_rmaker_param_create(PARAM_AUTO_CYCLE, NULL,
            esp_rmaker_bool(app_light_get_auto_cycle()), PROP_FLAG_READ | PROP_FLAG_WRITE);
    esp_rmaker_param_add_ui_type(cycle_param, ESP_RMAKER_UI_TOGGLE);
    esp_rmaker_device_add_param(light_device, cycle_param);

    /* Per-device Daily ON/OFF Schedule Timer ("ON|07:00|21:00" or "OFF|07:00|21:00") */
    char init_timer_buf[24];
    app_light_get_daily_timer(init_timer_buf, sizeof(init_timer_buf));
    esp_rmaker_param_t *timer_param = esp_rmaker_param_create(PARAM_DAILY_TIMER, NULL,
            esp_rmaker_str(init_timer_buf), PROP_FLAG_READ | PROP_FLAG_WRITE);
    esp_rmaker_device_add_param(light_device, timer_param);

    /* Daily Photoperiod (Anti-Algae Counter) exposed to Smartphone App */
    esp_rmaker_param_t *photo_param = esp_rmaker_param_create(PARAM_LIGHTING_TODAY, NULL,
            esp_rmaker_str("0h 00m / 8h"), PROP_FLAG_READ);
    esp_rmaker_device_add_param(light_device, photo_param);

    /* Power Management & ESP Insights status exposed to Smartphone App */
    esp_rmaker_param_t *pm_param = esp_rmaker_param_create("Power Mode", NULL,
            esp_rmaker_str(app_driver_get_state() ? "Performance (80MHz)" : "Optimize (LightSleep)"), PROP_FLAG_READ);
    esp_rmaker_device_add_param(light_device, pm_param);

    esp_rmaker_param_t *insights_param = esp_rmaker_param_create("ESP Insights", NULL,
            esp_rmaker_str("Active (MQTT Telemetry)"), PROP_FLAG_READ);
    esp_rmaker_device_add_param(light_device, insights_param);

    esp_rmaker_node_add_device(node, light_device);

    /* 6. Enable OTA using Topics (compatible with RainMaker Dashboard OTA Jobs) */
    esp_rmaker_ota_config_t ota_config = {
        .server_cert = ESP_RMAKER_OTA_DEFAULT_SERVER_CERT,
    };
    esp_rmaker_ota_enable(&ota_config, OTA_USING_TOPICS);

    /* 7. Enable Timezone, Scheduling & Scenes (Force Vietnam UTC+7 so Daily Timer matches phone) */
    esp_rmaker_timezone_service_enable();
    esp_rmaker_time_set_timezone("Asia/Ho_Chi_Minh");
    esp_rmaker_schedule_enable();
    esp_rmaker_scenes_enable();

    /* 8. Enable ESP Insights */
    app_insights_enable();

    /* Register custom diagnostics variables & metrics */
    esp_diag_variable_register(TAG, "light_power", "Light Power", "Aquarium", ESP_DIAG_DATA_TYPE_BOOL);
    esp_diag_variable_register(TAG, "light_bright", "Brightness", "Aquarium", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_variable_add_unit("light_bright", "%");
    esp_diag_variable_register(TAG, "light_hue", "Hue", "Aquarium", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_variable_register(TAG, "light_sat", "Saturation", "Aquarium", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_variable_add_unit("light_sat", "%");
    esp_diag_variable_register(TAG, "aqua_mode", "Aquarium Mode", "Aquarium", ESP_DIAG_DATA_TYPE_STR);
    esp_diag_variable_register(TAG, "light_effect", "Light Effect", "Aquarium", ESP_DIAG_DATA_TYPE_STR);
    esp_diag_variable_register(TAG, "daily_timer", "Daily Timer", "Aquarium", ESP_DIAG_DATA_TYPE_STR);
    esp_diag_variable_register(TAG, "auto_cycle", "Auto 24h Cycle", "Aquarium", ESP_DIAG_DATA_TYPE_BOOL);
    esp_diag_variable_register(TAG, "pm_mode", "Power Mode", "Power", ESP_DIAG_DATA_TYPE_STR);

    esp_diag_metrics_register(TAG, "cpu_freq_mhz", "CPU Frequency", "Power", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_metrics_add_unit("cpu_freq_mhz", "MHz");
    esp_diag_metrics_register(TAG, "pm_active", "PM Lock Active", "Power", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_metrics_register(TAG, "light_min_today", "Lighting Minutes Today", "Aquarium", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_metrics_add_unit("light_min_today", "min");

    esp_diag_variable_add_bool("light_power", app_driver_get_state());
    esp_diag_variable_add_uint("light_bright", app_light_get_brightness());
    esp_diag_variable_add_uint("light_hue", app_light_get_hue());
    esp_diag_variable_add_uint("light_sat", app_light_get_saturation());
    esp_diag_variable_add_str("aqua_mode", app_light_get_mode());
    esp_diag_variable_add_str("light_effect", app_light_get_effect());
    esp_diag_variable_add_str("daily_timer", init_timer_buf);
    esp_diag_variable_add_bool("auto_cycle", app_light_get_auto_cycle());
    esp_diag_variable_add_str("pm_mode", app_driver_get_state() ? "Performance (80MHz)" : "Optimize (LightSleep)");
    esp_diag_metrics_add_uint("pm_active", app_driver_get_state() ? 1 : 0);

    ESP_DIAG_EVENT(TAG, "Smart Aquarium Light initialized (WS2812B Strip GPIO 4 + Onboard GPIO 8)");

    /* 9. Start ESP RainMaker Agent */
    esp_rmaker_start();

    /* 10. Start Wi-Fi (or BLE Provisioning with fixed MAC-based QR/PoP so a printed sticker works even after Factory Reset) */
    err = app_wifi_start(POP_TYPE_MAC);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not start Wifi. Aborting!!!");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }
    ESP_DIAG_EVENT(TAG, "Wi-Fi connected and Smart Aquarium Light ready");

    while (1) {
        /* Update Auto 24h Circadian Cycle, Daily ON/OFF Timer & Photoperiod Counter */
        app_aquarium_cycle_tick();
        app_aquarium_timer_tick();
        app_aquarium_photoperiod_tick(5);

        /* 24/7 Network Self-Healing Watchdog:
         * If Wi-Fi says connected but Cloud MQTT/DNS is stuck down for >= 180s,
         * silently refresh Wi-Fi DHCP/ARP session without disturbing the LED strip. */
        if (s_wifi_has_ip && !s_mqtt_connected) {
            s_mqtt_down_sec += 5;
            if (s_mqtt_down_sec >= 180) {
                ESP_LOGW(TAG, "Wi-Fi Watchdog: Cloud MQTT down %ds -> refreshing Wi-Fi session (LED strip unaffected)", s_mqtt_down_sec);
                s_mqtt_down_sec = 0;
                s_wifi_has_ip = false;
                esp_wifi_disconnect();
            }
        } else {
            s_mqtt_down_sec = 0;
        }

        /* Post-OTA / Post-Boot RainMaker Init Guard:
         * On the very first boot after an OTA upgrade, ESP Insights detects "Insights metadata changed"
         * right when MQTT connects and can occasionally cause RainMaker's post-MQTT init task to stall.
         * Normal boot finishes RMAKER_EVENT_STARTED in ~1.2s after MQTT connect; if still not started
         * after 10s, perform an immediate clean reboot so Web/App version & MQTT control come up in ~18s. */
        if (!s_is_provisioning && s_mqtt_connected && !s_rmaker_started) {
            s_rmaker_stuck_sec += 5;
            if (s_rmaker_stuck_sec >= 10) {
                ESP_LOGW(TAG, "RainMaker params MQTT not ready 10s after MQTT connect (post-OTA metadata sync) -> fast clean reboot");
                vTaskDelay(pdMS_TO_TICKS(300));
                esp_restart();
            }
        } else {
            s_rmaker_stuck_sec = 0;
        }

        /* Update telemetry locally every 30s (0 MQTT budget for Local LAN),
         * and only publish to Cloud MQTT every 120s or when photoperiod text changes */
        static char last_photo_buf[32] = "";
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

            char photo_buf[32];
            app_aquarium_get_lighting_str(photo_buf, sizeof(photo_buf));

            bool photo_changed = (strcmp(photo_buf, last_photo_buf) != 0);
            if (photo_changed) {
                strncpy(last_photo_buf, photo_buf, sizeof(last_photo_buf) - 1);
                last_photo_buf[sizeof(last_photo_buf) - 1] = '\0';
            }

            if (i % 24 == 0) {
                /* Report to cloud once every 2 minutes to stay well within MQTT budget */
                esp_rmaker_param_update(photo_param, esp_rmaker_str(photo_buf));
                esp_rmaker_param_update_and_report(insights_param, esp_rmaker_str(telemetry_buf));
            } else {
                esp_rmaker_param_update(insights_param, esp_rmaker_str(telemetry_buf));
                esp_rmaker_param_update(photo_param, esp_rmaker_str(photo_buf));
            }
        }

        time_t now_t = 0;
        struct tm ti = {0};
        time(&now_t);
        localtime_r(&now_t, &ti);
        const char *fw_ver = esp_app_get_description()->version;
        if (ti.tm_year >= (2020 - 1900)) {
            ESP_LOGI(TAG, "[%02d] [Aquarium v%s] Time=%02d:%02d:%02d | Mode=%s | Effect=%s | Auto24h=%s",
                     i++, fw_ver, ti.tm_hour, ti.tm_min, ti.tm_sec,
                     app_light_get_mode(), app_light_get_effect(), app_light_get_auto_cycle() ? "ON" : "OFF");
        } else {
            ESP_LOGI(TAG, "[%02d] [Aquarium v%s] Time=SYNCING | Mode=%s | Effect=%s | Auto24h=%s",
                     i++, fw_ver, app_light_get_mode(), app_light_get_effect(), app_light_get_auto_cycle() ? "ON" : "OFF");
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
