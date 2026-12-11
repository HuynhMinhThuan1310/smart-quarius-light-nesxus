/* ESP32-C3 Light Example with SoftAP Provisioning and Minimalist Web Dashboard */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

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

#include "wifi_provisioning/manager.h"
#include "wifi_provisioning/scheme_softap.h"  // DÙNG CHUẨN SOFTAP
#include "qrcode.h"
#include "esp_http_server.h"

#include "light_driver.h"
#include "app_storage.h"
#include "app_priv.h"

#define LIGHT_ESP_MAXIMUM_RETRY 5

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

#define PROV_QR_VERSION         "v1"
#define PROV_TRANSPORT_SOFTAP   "softap"      // Giao thức SoftAP

static const char *TAG = "wifi station";

static EventGroupHandle_t s_wifi_event_group = NULL;
static int s_retry_num = 0;
static httpd_handle_t s_web_server = NULL;

/* ========================================================================= */
/*              GIAO DIỆN WEB NỀN TRẮNG TỐI GIẢN (KHÔNG LỖI FONT)            */
/* ========================================================================= */
static const char index_html[] = 
"<!DOCTYPE html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
"<title>ESP32-C3 Light</title>"
"<style>"
"body{display:flex;flex-direction:column;justify-content:center;align-items:center;height:80vh;background:#ffffff;font-family:sans-serif;margin:0;}"
"h2{color:#111;margin-bottom:25px;letter-spacing:1px;}"
"button{padding:18px 45px;font-size:20px;font-weight:bold;cursor:pointer;border:2px solid #111;border-radius:8px;background:#111;color:#fff;transition:0.1s;}"
"button:active{background:#555;}"
"</style></head>"
"<body>"
"<h2>ESP32-C3 LIGHT</h2>"
"<button id='b' onclick=\"fetch('/api/toggle').then(r=>r.json()).then(u)\">BAT / TAT</button>"
"<script>"
"function u(d){"
"b.innerText = d.state ? 'TAT DEN' : 'BAT DEN';"
"b.style.background = d.state ? '#111111' : '#ffffff';"
"b.style.color = d.state ? '#ffffff' : '#111111';"
"}"
"fetch('/api/status').then(r=>r.json()).then(u);"
"</script></body></html>";

/* ========================================================================= */
/*                        HTTP SERVER REQUEST HANDLERS                       */
/* ========================================================================= */
static esp_err_t index_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, index_html, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t status_get_handler(httpd_req_t *req)
{
    char json[40];
    snprintf(json, sizeof(json), "{\"state\":%d}", app_driver_get_state() ? 1 : 0);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t toggle_get_handler(httpd_req_t *req)
{
    bool new_state = !app_driver_get_state();
    app_driver_set_state(new_state);
    return status_get_handler(req);
}

static void start_webserver(void)
{
    if (s_web_server != NULL) return;

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 4;
    config.stack_size = 8192;

    if (httpd_start(&s_web_server, &config) == ESP_OK) {
        httpd_uri_t index_uri = { .uri = "/", .method = HTTP_GET, .handler = index_get_handler };
        httpd_register_uri_handler(s_web_server, &index_uri);

        httpd_uri_t status_uri = { .uri = "/api/status", .method = HTTP_GET, .handler = status_get_handler };
        httpd_register_uri_handler(s_web_server, &status_uri);

        httpd_uri_t toggle_uri = { .uri = "/api/toggle", .method = HTTP_GET, .handler = toggle_get_handler };
        httpd_register_uri_handler(s_web_server, &toggle_uri);
    }
}

/* ========================================================================= */
/*                   WIFI & SOFTAP PROVISIONING CODE                         */
/* ========================================================================= */
static void get_device_service_name(char *service_name, size_t max)
{
    uint8_t eth_mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, eth_mac);
    // Tên Wi-Fi SoftAP mà ESP32 tự phát ra: ví dụ PROV_11929C
    snprintf(service_name, max, "PROV_%02X%02X%02X", eth_mac[3], eth_mac[4], eth_mac[5]);
}

static void wifi_prov_print_qr(const char *name, const char *pop, const char *transport)
{
    char payload[150];
    snprintf(payload, sizeof(payload), "{\"ver\":\"%s\",\"name\":\"%s\",\"pop\":\"%s\",\"transport\":\"%s\"}",
             PROV_QR_VERSION, name, pop, transport);
    ESP_LOGI(TAG, "Scan this QR code from the provisioning application for Provisioning.");
    esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
    esp_qrcode_generate(&cfg, payload);
}

static void event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < LIGHT_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG, "connect to the AP fail");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *) event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);

        /* Khởi động Web Server */
        start_webserver();
        ESP_LOGI(TAG, "\n==================================================");
        ESP_LOGI(TAG, " WEB SERVER DA SAN SANG!");
        ESP_LOGI(TAG, " Truy cap trinh duyet: http://" IPSTR, IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "==================================================\n");
    }
}

static void wifi_initialize(void)
{
    s_wifi_event_group = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Khởi tạo cả Station và Access Point (SoftAP)
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_PROV_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL));
}

static void wifi_station_initialize(void)
{
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "wifi_station_initialize finished.");
}

static void wifi_prov_mgr_initialize(void)
{
    /* CẤU HÌNH THEO PHƯƠNG PHÁP SOFTAP */
    wifi_prov_mgr_config_t config = {
        .scheme = wifi_prov_scheme_softap,
        .scheme_event_handler = WIFI_PROV_EVENT_HANDLER_NONE
    };
    ESP_ERROR_CHECK(wifi_prov_mgr_init(config));

    bool provisioned = false;
    ESP_ERROR_CHECK(wifi_prov_mgr_is_provisioned(&provisioned));

    if (!provisioned) {
        ESP_LOGI(TAG, "Starting SoftAP provisioning");
        char service_name[12];
        get_device_service_name(service_name, sizeof(service_name));
        wifi_prov_security_t security = WIFI_PROV_SECURITY_1;
        const char *pop = "abcd1234";

        /* Bắt đầu phát mạng Wi-Fi SoftAP tên PROV_xxxxxx (mật khẩu mở NULL) */
        ESP_ERROR_CHECK(wifi_prov_mgr_start_provisioning(security, pop, service_name, NULL));

        /* In mã QR chứa transport = softap */
        wifi_prov_print_qr(service_name, pop, PROV_TRANSPORT_SOFTAP);
    } else {
        ESP_LOGI(TAG, "Already provisioned, starting Wi-Fi STA");
        wifi_prov_mgr_deinit();
        wifi_station_initialize();
    }
}

void app_main(void)
{
    int i = 0;
    app_storage_init();
    app_driver_init();
    wifi_initialize();
    wifi_prov_mgr_initialize();

    while (1) {
        ESP_LOGI(TAG, "[%02d] Smart Light Running...", i++);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}