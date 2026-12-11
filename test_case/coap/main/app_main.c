/* ESP32-C3 Light Example - CoAP Server

   This example code is in the Public Domain (or CC0 licensed, at your option.)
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

#include "app_storage.h"
#include "app_priv.h"
#include "coap3/coap.h"

// 0: CoAP chuẩn không mã hóa qua UDP (Port 5683, dễ test nhất)
// 1: CoAPS qua DTLS (Port 5684, cần client hỗ trợ PSK)
#define LIGHT_SUPPORT_DTLS      0
#define LIGHT_ESP_WIFI_SSID     "riprip"
#define LIGHT_ESP_WIFI_PASS     "4444333333"
#define LIGHT_ESP_MAXIMUM_RETRY 5

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static const char *TAG = "coap";
static EventGroupHandle_t s_wifi_event_group = NULL;
static int s_retry_num = 0;

static void event_handler(void *arg, esp_event_base_t event_base,
                          int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < LIGHT_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP (%d/%d)", s_retry_num, LIGHT_ESP_MAXIMUM_RETRY);
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG, "connect to the AP fail");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *) event_data;
        ESP_LOGI(TAG, "got ip: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static void wifi_initialize(void)
{
    s_wifi_event_group = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL));
}

static void wifi_station_initialize(void)
{
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = LIGHT_ESP_WIFI_SSID,
            .password = LIGHT_ESP_WIFI_PASS,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false
            },
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_station_initialize finished.");

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE, pdFALSE, portMAX_DELAY);

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "connected to ap SSID:%s", LIGHT_ESP_WIFI_SSID);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "Failed to connect to SSID:%s", LIGHT_ESP_WIFI_SSID);
    }
}

static char buf[100] = "{\"status\": true}";

// CoAP GET: Đọc trạng thái đèn
static void esp_coap_get(coap_resource_t *resource,
                  coap_session_t *session,
                  const coap_pdu_t *request,
                  const coap_string_t *query,
                  coap_pdu_t *response)
{
    bool state = app_driver_get_state();
    snprintf(buf, sizeof(buf), "{\"status\": %s}", state ? "true" : "false");

    coap_add_data_blocked_response(request, response,
                                   COAP_MEDIATYPE_TEXT_PLAIN, 0,
                                   strlen(buf),
                                   (const uint8_t *)buf);
    ESP_LOGI(TAG, "CoAP GET handler replied: %s", buf);
}

// CoAP PUT: Điều khiển bật/tắt đèn
static void esp_coap_put(coap_resource_t *resource,
                  coap_session_t *session,
                  const coap_pdu_t *request,
                  const coap_string_t *query,
                  coap_pdu_t *response)
{
    size_t size;
    const unsigned char *data;

    coap_resource_notify_observers(resource, NULL);

    /* Đọc dữ liệu CoAP từ client gửi lên */
    (void)coap_get_data(request, &size, &data);

    if (size > 0 && size < sizeof(buf)) {
        memcpy(buf, data, size);
        buf[size] = 0;
        ESP_LOGI(TAG, "CoAP PUT received (%d bytes): %s", size, buf);

        // Xử lý bật / tắt đèn LED thực tế
        if (strstr(buf, "true") || strstr(buf, "1") || strstr(buf, "on")) {
            app_driver_set_state(true);
            ESP_LOGI(TAG, "Light turned ON");
        } else if (strstr(buf, "false") || strstr(buf, "0") || strstr(buf, "off")) {
            app_driver_set_state(false);
            ESP_LOGI(TAG, "Light turned OFF");
        }

        coap_pdu_set_code(response, COAP_RESPONSE_CODE(204)); // 2.04 Changed
    } else {
        coap_pdu_set_code(response, COAP_RESPONSE_CODE(500));
    }
}

static void coap_server_task(void *pvParameters)
{
    coap_context_t *ctx = NULL;
    coap_address_t serv_addr;
    coap_resource_t *resource = NULL;

    while (1) {
        coap_endpoint_t *ep = NULL;
        unsigned wait_ms;

        // Khởi tạo địa chỉ IPv4 (thay vì IPv6) để tương thích mạng LAN
        coap_address_init(&serv_addr);
        serv_addr.addr.sin.sin_family = AF_INET;
        serv_addr.addr.sin.sin_addr.s_addr = htonl(INADDR_ANY);
        serv_addr.addr.sin.sin_port = htons(COAP_DEFAULT_PORT);

        ctx = coap_new_context(NULL);
        if (!ctx) {
            ESP_LOGE(TAG, "coap_new_context() failed");
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }

        ep = coap_new_endpoint(ctx, &serv_addr, COAP_PROTO_UDP);
        if (!ep) {
            ESP_LOGE(TAG, "udp: coap_new_endpoint() failed");
            goto clean_up;
        }

        ESP_LOGI(TAG, "CoAP Server listening on port %d (IPv4)...", COAP_DEFAULT_PORT);

        // Tạo resource CoAP: /light
        resource = coap_resource_init(coap_make_str_const("light"), 0);
        if (!resource) {
            ESP_LOGE(TAG, "coap_resource_init() failed");
            goto clean_up;
        }

        coap_register_handler(resource, COAP_REQUEST_GET, esp_coap_get);
        coap_register_handler(resource, COAP_REQUEST_PUT, esp_coap_put);
        coap_register_handler(resource, COAP_REQUEST_POST, esp_coap_put); 
        coap_resource_set_get_observable(resource, 1);
        coap_add_resource(ctx, resource);

        wait_ms = COAP_RESOURCE_CHECK_TIME * 1000;

        while (1) {
            int result = coap_run_once(ctx, wait_ms);
            if (result < 0) {
                break;
            } else if (result && (unsigned)result < wait_ms) {
                wait_ms -= result;
            } else {
                wait_ms = COAP_RESOURCE_CHECK_TIME * 1000;
            }
        }

    clean_up:
        if (ctx) {
            coap_free_context(ctx);
            coap_cleanup();
            ctx = NULL;
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
    vTaskDelete(NULL);
}

void app_main(void)
{
    int i = 0;
    ESP_LOGI(TAG, "app_main start");

    // NVS Flash initialization
    ESP_LOGI(TAG, "NVS Flash initialization");
    app_storage_init();

    // Application driver initialization
    ESP_LOGI(TAG, "Application driver initialization");
    app_driver_init();

    // Wi-Fi initialization
    ESP_LOGI(TAG, "Wi-Fi initialization");
    wifi_initialize();
    wifi_station_initialize();

    // Khởi tạo CoAP Server trên task riêng (Stack 8192 bytes)
    xTaskCreate(coap_server_task, "coap_server", 8192, NULL, 5, NULL);

    while (1) {
        ESP_LOGI(TAG, "[%02d] CoAP service running...", i++);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
