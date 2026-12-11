/* ESP32-C3 Light Example - TCP Socket */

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

// 0: ESP32 làm TCP SERVER (Khuyên dùng - điện thoại/PC kết nối vào để điều khiển)
// 1: ESP32 làm TCP CLIENT (kết nối đến HOST_IP)
#define LIGHT_TCP_CLIENT        0
#define LIGHT_ESP_WIFI_SSID     "Tvt"
#define LIGHT_ESP_WIFI_PASS     "06042004"
#define LIGHT_ESP_MAXIMUM_RETRY 5
#define HOST_IP                 "192.168.3.80"
#define PORT                    3333

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static const char *TAG = "tcp socket";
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
        ESP_LOGI(TAG, "Connected to AP SSID:%s", LIGHT_ESP_WIFI_SSID);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "Failed to connect to SSID:%s", LIGHT_ESP_WIFI_SSID);
    }
}

static void tcp_server_task(void *pvParameters)
{
    char rx_buffer[128] = {0};
    char addr_str[32] = {0};
    struct sockaddr_in server_addr;

    int listenfd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenfd < 0) {
        ESP_LOGE(TAG, "Unable to create socket: errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    int opt = 1;
    setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(PORT);

    int ret = bind(listenfd, (struct sockaddr *)&server_addr, sizeof(server_addr));
    if (ret < 0) {
        ESP_LOGE(TAG, "Socket unable to bind: errno %d", errno);
        close(listenfd);
        vTaskDelete(NULL);
        return;
    }

    ret = listen(listenfd, 2);
    if (ret < 0) {
        ESP_LOGE(TAG, "Error occurred during listen: errno %d", errno);
        close(listenfd);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "TCP Server listening on port %d...", PORT);

    while (1) {
        struct sockaddr_in source_addr;
        socklen_t addr_len = sizeof(source_addr);
        int sock = accept(listenfd, (struct sockaddr *)&source_addr, &addr_len);
        if (sock < 0) {
            ESP_LOGE(TAG, "Unable to accept connection: errno %d", errno);
            break;
        }

        inet_ntoa_r(source_addr.sin_addr, addr_str, sizeof(addr_str) - 1);
        ESP_LOGI(TAG, "Client connected from: %s", addr_str);

        // Lời chào và hướng dẫn
        const char *welcome_msg = "ESP32-C3 TCP Server Ready!\r\nSend 'on'/'1' to turn ON, 'off'/'0' to turn OFF, 'status' to get state.\r\n";
        send(sock, welcome_msg, strlen(welcome_msg), 0);

        int len;
        do {
            len = recv(sock, rx_buffer, sizeof(rx_buffer) - 1, 0);
            if (len < 0) {
                ESP_LOGE(TAG, "recv failed: errno %d", errno);
                break;
            } else if (len == 0) {
                ESP_LOGI(TAG, "Connection closed by client");
                break;
            }

            rx_buffer[len] = '\0';
            ESP_LOGI(TAG, "Received (%d bytes): %s", len, rx_buffer);

            // Điều khiển đèn
            if (strstr(rx_buffer, "on") || strstr(rx_buffer, "open") || strstr(rx_buffer, "1") || strstr(rx_buffer, "true")) {
                app_driver_set_state(true);
                const char *reply = "OK: Light is ON\r\n";
                send(sock, reply, strlen(reply), 0);
            } else if (strstr(rx_buffer, "off") || strstr(rx_buffer, "close") || strstr(rx_buffer, "0") || strstr(rx_buffer, "false")) {
                app_driver_set_state(false);
                const char *reply = "OK: Light is OFF\r\n";
                send(sock, reply, strlen(reply), 0);
            } else if (strstr(rx_buffer, "status")) {
                bool state = app_driver_get_state();
                char reply[64];
                snprintf(reply, sizeof(reply), "Current status: %s\r\n", state ? "ON" : "OFF");
                send(sock, reply, strlen(reply), 0);
            } else {
                const char *reply = "Unknown command. Use: on / off / status\r\n";
                send(sock, reply, strlen(reply), 0);
            }
        } while (len > 0);

        shutdown(sock, 0);
        close(sock);
        ESP_LOGI(TAG, "Socket closed for client: %s", addr_str);
    }

    close(listenfd);
    vTaskDelete(NULL);
}

static void tcp_client_task(void *pvParameters)
{
    char *payload = "Open the light";
    struct sockaddr_in dest_addr;
    dest_addr.sin_addr.s_addr = inet_addr(HOST_IP);
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(PORT);

    while (1) {
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            ESP_LOGE(TAG, "Unable to create socket: errno %d", errno);
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        ESP_LOGI(TAG, "Connecting to %s:%d...", HOST_IP, PORT);
        int ret = connect(sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
        if (ret != 0) {
            ESP_LOGE(TAG, "Socket unable to connect: errno %d (Check server IP/port)", errno);
            close(sock);
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        ESP_LOGI(TAG, "Successfully connected to server, sending message...");
        send(sock, payload, strlen(payload), 0);

        char rx_buf[128];
        int len = recv(sock, rx_buf, sizeof(rx_buf) - 1, 0);
        if (len > 0) {
            rx_buf[len] = '\0';
            ESP_LOGI(TAG, "Received from server: %s", rx_buf);
        }

        shutdown(sock, 0);
        close(sock);
        vTaskDelay(pdMS_TO_TICKS(5000));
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

    // Application driver (LED + Button) initialization
    ESP_LOGI(TAG, "Application driver initialization");
    app_driver_init();

    // Wi-Fi initialization
    ESP_LOGI(TAG, "Wi-Fi initialization");
    wifi_initialize();
    wifi_station_initialize();

#if LIGHT_TCP_CLIENT
    xTaskCreate(tcp_client_task, "tcp_client", 4096, NULL, 5, NULL);
#else
    xTaskCreate(tcp_server_task, "tcp_server", 4096, NULL, 5, NULL);
#endif

    while (1) {
        ESP_LOGI(TAG, "[%02d] System running...", i++);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}