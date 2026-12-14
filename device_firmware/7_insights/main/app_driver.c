/*
   Smart Aquarium Light Driver (WS2812B 5V 3-Wire LED Strip + Onboard WS2812 Mirror)
   - External WS2812B Strip DIN on GPIO 4 (AQUA_WS2812_NUM_LEDS LEDs, RMT TX Channel 0)
   - Onboard WS2812 Mirror LED on GPIO 8 (1 LED, RMT TX Channel 1)
   - Smooth Gamma 2.2 Fade transitions to prevent fish stress
   - Slow Breathing Indicator during BLE Provisioning (Blue) & Wi-Fi Connecting (Cyan)
   - NVS Power-Loss Memory (restores exact state after power outage)
   - Aquarium Spectrum Modes + Auto 24h Circadian Cycle + Photoperiod Algae Guard
*/

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "nvs.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "driver/rmt_tx.h"
#include "driver/gpio.h"
#include "soc/gpio_struct.h"
#include "esp_cpu.h"
#include "esp_clk_tree.h"
#include "esp_rom_sys.h"
#include "esp_pm.h"
#include "iot_button.h"

#include <esp_rmaker_utils.h>
#include "esp_rmaker_core.h"
#include "esp_rmaker_standard_types.h"
#include "esp_rmaker_standard_params.h"
#include "esp_diagnostics.h"
#include "esp_diagnostics_metrics.h"
#include "esp_diagnostics_variables.h"

#include DEVELOPMENT_BOARD
#include "app_priv.h"

#define TAG "aqua_ws2812b"

#define REBOOT_DELAY            2
#define WS2812_RMT_RES_HZ       10000000
#define AQUA_NVS_NAMESPACE      "aqua_cfg"
#define AQUA_ALGAE_LIMIT_MIN    480  /* 8 hours/day algae bloom alert threshold */

/* 2 External Offline Control Buttons (Active LOW -> connect button between GPIO and GND) */
#ifndef AQUA_BTN_MODE_GPIO
#define AQUA_BTN_MODE_GPIO      5    /* External Button 1 (Mode): 1-click=Cycle Mode, 2-click=Cycle Effect */
#endif
#ifndef AQUA_BTN_BRIGHT_GPIO
#define AQUA_BTN_BRIGHT_GPIO    6    /* External Button 2 (Power): 1-click=Power ON/OFF, 2-click=Brightness, Hold 5s=Factory Reset */
#endif
#define AQUA_BTN_DEBOUNCE_US    250000LL /* 250ms extra software debounce on top of iot_button timer debounce */

static bool g_output_state = DEFAULT_POWER;
static uint16_t g_hue = DEFAULT_HUE;
static uint16_t g_saturation = DEFAULT_SATURATION;
static uint16_t g_brightness = DEFAULT_BRIGHTNESS;
static char g_aqua_mode[24] = AQUA_MODE_DAYLIGHT;
static char g_light_effect[24] = AQUA_EFFECT_STATIC;
static bool g_auto_cycle = false;
static int g_last_cycle_phase = -1;

/* Per-device Daily ON/OFF Schedule Timer (stored in NVS, runs via SNTP local time) */
static bool g_timer_enabled = false;
static uint16_t g_timer_on_min = 7 * 60;    /* Default 07:00 */
static uint16_t g_timer_off_min = 21 * 60;  /* Default 21:00 */
static int g_last_timer_minute = -1;

/* Dynamic WS2812B effect task (only runs when Power=ON and Effect!=Static) */
static TaskHandle_t s_effect_task = NULL;

/* Current rendered RGB (for smooth software fade on WS2812B) */
static uint8_t s_cur_r = 0, s_cur_g = 0, s_cur_b = 0;

/* Daily photoperiod tracker (anti-algae guard) */
static uint32_t g_on_seconds_today = 0;
static int g_last_day_of_year = -1;
static bool g_algae_alert_sent = false;

/* Network breathing indicator task */
static volatile aqua_net_indicator_t g_net_ind_state = AQUA_NET_IND_NONE;
static TaskHandle_t s_net_ind_task = NULL;

/* Dedicated Hardware RMT (XTAL 40MHz, full 96 symbols) for 30-LED WS2812B Strip (GPIO 4)
 * + lightweight 1-LED GPIO bit-bang for Onboard status LED (GPIO 8) */
static rmt_channel_handle_t s_strip_chan = NULL;
static rmt_encoder_handle_t s_strip_encoder = NULL;
static portMUX_TYPE s_ws2812_spinlock = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_strip_buf[AQUA_WS2812_NUM_LEDS * 3];
static SemaphoreHandle_t s_led_mutex = NULL;

/* Gamma 2.2 correction table for accurate WS2812B color perception */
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

static void hsv_to_rgb(uint16_t h, uint16_t s, uint16_t v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    h %= 360;
    if (s > 100) s = 100;
    if (v > 100) v = 100;

    uint32_t rgb_max = (v * 255) / 100;
    uint32_t rgb_min = rgb_max * (100 - s) / 100;

    uint32_t i = h / 60;
    uint32_t diff = h % 60;
    uint32_t rgb_adj = (rgb_max - rgb_min) * diff / 60;

    switch (i) {
    case 0: *r = rgb_max; *g = rgb_min + rgb_adj; *b = rgb_min; break;
    case 1: *r = rgb_max - rgb_adj; *g = rgb_max; *b = rgb_min; break;
    case 2: *r = rgb_min; *g = rgb_max; *b = rgb_min + rgb_adj; break;
    case 3: *r = rgb_min; *g = rgb_max - rgb_adj; *b = rgb_max; break;
    case 4: *r = rgb_min + rgb_adj; *g = rgb_min; *b = rgb_max; break;
    default: *r = rgb_max; *g = rgb_min; *b = rgb_max - rgb_adj; break;
    }
}

/* ==================== NVS Power-Loss Memory ==================== */
static void aqua_nvs_save(void)
{
    nvs_handle_t handle;
    if (nvs_open(AQUA_NVS_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK) {
        nvs_set_u8(handle, "power", g_output_state ? 1 : 0);
        nvs_set_u16(handle, "hue", g_hue);
        nvs_set_u16(handle, "sat", g_saturation);
        nvs_set_u16(handle, "bright", g_brightness);
        nvs_set_u8(handle, "auto24", g_auto_cycle ? 1 : 0);
        nvs_set_str(handle, "mode", g_aqua_mode);
        nvs_set_str(handle, "effect", g_light_effect);
        nvs_set_u8(handle, "tmr_en", g_timer_enabled ? 1 : 0);
        nvs_set_u16(handle, "tmr_on", g_timer_on_min);
        nvs_set_u16(handle, "tmr_off", g_timer_off_min);
        nvs_commit(handle);
        nvs_close(handle);
    }
}

static void aqua_nvs_load(void)
{
    nvs_handle_t handle;
    if (nvs_open(AQUA_NVS_NAMESPACE, NVS_READONLY, &handle) == ESP_OK) {
        uint8_t u8_val = 0;
        uint16_t u16_val = 0;
        size_t str_len = sizeof(g_aqua_mode);

        if (nvs_get_u8(handle, "power", &u8_val) == ESP_OK) g_output_state = (u8_val != 0);
        if (nvs_get_u16(handle, "hue", &u16_val) == ESP_OK) g_hue = u16_val;
        if (nvs_get_u16(handle, "sat", &u16_val) == ESP_OK) g_saturation = u16_val;
        if (nvs_get_u16(handle, "bright", &u16_val) == ESP_OK) g_brightness = u16_val;
        if (nvs_get_u8(handle, "auto24", &u8_val) == ESP_OK) g_auto_cycle = (u8_val != 0);
        nvs_get_str(handle, "mode", g_aqua_mode, &str_len);
        size_t eff_len = sizeof(g_light_effect);
        nvs_get_str(handle, "effect", g_light_effect, &eff_len);
        if (nvs_get_u8(handle, "tmr_en", &u8_val) == ESP_OK) g_timer_enabled = (u8_val != 0);
        if (nvs_get_u16(handle, "tmr_on", &u16_val) == ESP_OK && u16_val < 1440) g_timer_on_min = u16_val;
        if (nvs_get_u16(handle, "tmr_off", &u16_val) == ESP_OK && u16_val < 1440) g_timer_off_min = u16_val;
        nvs_close(handle);

        ESP_LOGI(TAG, "Restored from NVS: Power=%d Mode=%s Effect=%s H=%d S=%d B=%d Auto24h=%d Timer=%d(%02d:%02d-%02d:%02d)",
                 g_output_state, g_aqua_mode, g_light_effect, g_hue, g_saturation, g_brightness, g_auto_cycle,
                 g_timer_enabled, g_timer_on_min / 60, g_timer_on_min % 60, g_timer_off_min / 60, g_timer_off_min % 60);
    }
}

/* ==================== WS2812B Hardware RMT (XTAL 40MHz, 96 symbols) on GPIO 4 ====================
 * Uses 40MHz XTAL directly (immune to 10-80MHz DFS scaling!) + full 96-symbol ESP32-C3 TX buffer
 * + official espressif/led_strip timing: T0H=300ns/T0L=900ns, T1H=900ns/T1L=300ns, 300us latch. */
static esp_err_t ws2812_strip_rmt_init(int gpio_num)
{
    rmt_tx_channel_config_t tx_chan_cfg = {
        .clk_src = RMT_CLK_SRC_XTAL, /* 40 MHz Quartz Crystal: exact 100ns/tick regardless of CPU DFS */
        .gpio_num = gpio_num,
        .mem_block_symbols = 96,     /* Full ESP32-C3 TX RMT RAM dedicated to 30-LED strip */
        .resolution_hz = WS2812_RMT_RES_HZ,
        .trans_queue_depth = 4,
        .intr_priority = 3,
    };
    ESP_ERROR_CHECK(rmt_new_tx_channel(&tx_chan_cfg, &s_strip_chan));

    /* Official espressif/led_strip WS2812B timing at 10 MHz (100ns/tick) */
    rmt_bytes_encoder_config_t bytes_enc_cfg = {
        .bit0 = { .level0 = 1, .duration0 = 3, .level1 = 0, .duration1 = 9 }, /* 300ns H, 900ns L */
        .bit1 = { .level0 = 1, .duration0 = 9, .level1 = 0, .duration1 = 3 }, /* 900ns H, 300ns L */
        .flags.msb_first = 1,
    };
    ESP_ERROR_CHECK(rmt_new_bytes_encoder(&bytes_enc_cfg, &s_strip_encoder));
    /* Keep RMT disabled when idle so its PM lock never blocks DFS 10MHz / Light Sleep */
    gpio_set_drive_capability(gpio_num, GPIO_DRIVE_CAP_3);
    return ESP_OK;
}

static esp_err_t ws2812_board_gpio_init(int gpio_num)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << gpio_num),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    gpio_set_level(gpio_num, 0);
    return ESP_OK;
}

static void IRAM_ATTR ws2812_board_send_1led(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t grb[3] = { g, r, b };
    uint32_t cpu_hz = 80000000;
    esp_clk_tree_src_get_freq_hz(SOC_MOD_CLK_CPU, ESP_CLK_TREE_SRC_FREQ_PRECISION_CACHED, &cpu_hz);
    uint32_t cpu_mhz = cpu_hz / 1000000;
    if (cpu_mhz < 40) cpu_mhz = 80;
    uint32_t t0h = (cpu_mhz * 350) / 1000;
    uint32_t t1h = (cpu_mhz * 750) / 1000;
    uint32_t ttot = (cpu_mhz * 1250) / 1000;
    uint32_t pin_mask = 1UL << LIGHT_GPIO_WS2812;

    portENTER_CRITICAL(&s_ws2812_spinlock);
    for (int i = 0; i < 3; i++) {
        uint8_t byte = grb[i];
        for (int bit = 7; bit >= 0; bit--) {
            uint32_t start = esp_cpu_get_cycle_count();
            GPIO.out_w1ts.val = pin_mask;
            uint32_t high_ticks = (byte & (1U << bit)) ? t1h : t0h;
            while ((esp_cpu_get_cycle_count() - start) < high_ticks) {}
            GPIO.out_w1tc.val = pin_mask;
            while ((esp_cpu_get_cycle_count() - start) < ttot) {}
        }
    }
    portEXIT_CRITICAL(&s_ws2812_spinlock);
    esp_rom_delay_us(60);
}

static void ws2812_strip_flush_locked(void)
{
    if (!s_strip_chan || !s_strip_encoder) return;
    if (rmt_enable(s_strip_chan) == ESP_OK) {
        rmt_transmit_config_t tx_cfg = { .loop_count = 0 };
        if (rmt_transmit(s_strip_chan, s_strip_encoder, s_strip_buf, sizeof(s_strip_buf), &tx_cfg) == ESP_OK) {
            rmt_tx_wait_all_done(s_strip_chan, 100);
            esp_rom_delay_us(300); /* >=280us WS2812B-V5 latch */
        }
        rmt_disable(s_strip_chan); /* Release RMT PM lock immediately after frame latch */
    }
}

static void ws2812_write_instant(uint8_t r, uint8_t g, uint8_t b)
{
    if (s_led_mutex) xSemaphoreTake(s_led_mutex, portMAX_DELAY);

    s_cur_r = r;
    s_cur_g = g;
    s_cur_b = b;

    /* 1. Drive external WS2812B 5V Strip on GPIO 4 via Hardware RMT (XTAL 40MHz, 96 symbols) */
    for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
        s_strip_buf[i * 3 + 0] = g;
        s_strip_buf[i * 3 + 1] = r;
        s_strip_buf[i * 3 + 2] = b;
    }
    ws2812_strip_flush_locked();

    /* 2. Mirror same color to onboard WS2812 on GPIO 8 ONLY when network indicator is idle */
    if (g_net_ind_state == AQUA_NET_IND_NONE) {
        ws2812_board_send_1led(r, g, b);
    }

    if (s_led_mutex) xSemaphoreGive(s_led_mutex);
}

/* Drive ONLY the onboard status LED (GPIO 8) without disturbing the main aquarium strip (GPIO 4) */
static void ws2812_board_write(uint8_t r, uint8_t g, uint8_t b)
{
    if (s_led_mutex) xSemaphoreTake(s_led_mutex, portMAX_DELAY);
    ws2812_board_send_1led(r, g, b);
    if (s_led_mutex) xSemaphoreGive(s_led_mutex);
}

/* Flush per-pixel s_strip_buf[] to GPIO 4 via Hardware RMT and mirror a representative color to GPIO 8 */
static void ws2812_flush_frame(uint8_t mirror_r, uint8_t mirror_g, uint8_t mirror_b)
{
    if (s_led_mutex) xSemaphoreTake(s_led_mutex, portMAX_DELAY);

    s_cur_r = mirror_r;
    s_cur_g = mirror_g;
    s_cur_b = mirror_b;

    ws2812_strip_flush_locked();

    if (g_net_ind_state == AQUA_NET_IND_NONE) {
        ws2812_board_send_1led(mirror_r, mirror_g, mirror_b);
    }

    if (s_led_mutex) xSemaphoreGive(s_led_mutex);
}

/* ==================== Dynamic WS2812B Aquarium Effects Task ==================== */
static void aquarium_effect_task(void *arg)
{
    uint32_t frame = 0;
    float cloud_pos = -6.0f;
    int storm_cooldown = 15;
    int storm_flash_frames = 0;
    int storm_center = AQUA_WS2812_NUM_LEDS / 2;
    int storm_width = 4;
    uint8_t sparkle_lvl[AQUA_WS2812_NUM_LEDS];
    memset(sparkle_lvl, 0, sizeof(sparkle_lvl));

    while (g_output_state && strcmp(g_light_effect, AQUA_EFFECT_STATIC) != 0) {
        if (g_net_ind_state == AQUA_NET_IND_OTA_UPDATING ||
            g_net_ind_state == AQUA_NET_IND_PROVISIONING ||
            g_net_ind_state == AQUA_NET_IND_PROV_CONNECTING ||
            g_net_ind_state == AQUA_NET_IND_PROV_FAIL) {
            vTaskDelay(pdMS_TO_TICKS(150));
            continue;
        }
        uint8_t base_r = 0, base_g = 0, base_b = 0;
        hsv_to_rgb(g_hue, g_saturation, g_brightness, &base_r, &base_g, &base_b);

        uint8_t mid_r = s_gamma8[base_r];
        uint8_t mid_g = s_gamma8[base_g];
        uint8_t mid_b = s_gamma8[base_b];

        if (strcmp(g_light_effect, AQUA_EFFECT_SHIMMER) == 0) {
            /* Water Shimmer: vivid dual overlapping caustic ripples across 3 sticks (24 LEDs) */
            float t = frame * 0.24f;
            for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
                float w1 = sinf(t + i * 0.60f);
                float w2 = sinf(t * 0.72f - i * 0.40f);
                float mod = 0.65f + 0.35f * ((w1 + w2) * 0.5f); /* 0.35 .. 1.00 clearly visible */
                if (mod < 0.35f) mod = 0.35f;
                if (mod > 1.00f) mod = 1.00f;

                int r = (int)(base_r * mod);
                int g = (int)(base_g * mod);
                int b = (int)(base_b * mod);
                /* Crisp aqua glint on wave crests */
                if (mod > 0.88f) {
                    int glint = (int)((mod - 0.88f) * 320.0f);
                    g = (g + glint > 255) ? 255 : (g + glint);
                    b = (b + glint > 255) ? 255 : (b + glint);
                }
                uint8_t gr = s_gamma8[r];
                uint8_t gg = s_gamma8[g];
                uint8_t gb = s_gamma8[b];
                s_strip_buf[i * 3 + 0] = gg;
                s_strip_buf[i * 3 + 1] = gr;
                s_strip_buf[i * 3 + 2] = gb;
                if (i == AQUA_WS2812_NUM_LEDS / 2) { mid_r = gr; mid_g = gg; mid_b = gb; }
            }
            ws2812_flush_frame(mid_r, mid_g, mid_b);

        } else if (strcmp(g_light_effect, AQUA_EFFECT_CLOUD) == 0) {
            /* Cloud Passing: brisk clearly visible drifting shadow band across the water surface */
            cloud_pos += 0.28f;
            if (cloud_pos > AQUA_WS2812_NUM_LEDS + 6.0f) {
                cloud_pos = -6.0f;
            }
            for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
                float dist = fabsf((float)i - cloud_pos);
                float shadow = 0.0f;
                if (dist < 6.0f) {
                    shadow = 0.78f * cosf((dist / 6.0f) * 1.5708f);
                }
                float mod = 1.0f - shadow; /* 0.22 .. 1.00 */
                uint8_t gr = s_gamma8[(int)(base_r * mod)];
                uint8_t gg = s_gamma8[(int)(base_g * mod)];
                uint8_t gb = s_gamma8[(int)(base_b * mod)];
                s_strip_buf[i * 3 + 0] = gg;
                s_strip_buf[i * 3 + 1] = gr;
                s_strip_buf[i * 3 + 2] = gb;
                if (i == AQUA_WS2812_NUM_LEDS / 2) { mid_r = gr; mid_g = gg; mid_b = gb; }
            }
            ws2812_flush_frame(mid_r, mid_g, mid_b);

        } else if (strcmp(g_light_effect, AQUA_EFFECT_STORM) == 0) {
            /* Thunderstorm: bright atmospheric storm-blue sky with lively localized lightning flashes */
            uint16_t storm_bright = (g_brightness * 78) / 100;
            if (storm_bright < 28) storm_bright = 28;
            uint8_t sr = 0, sg = 0, sb = 0;
            hsv_to_rgb(215, 75, storm_bright, &sr, &sg, &sb);

            if (storm_flash_frames > 0) {
                storm_flash_frames--;
            } else if (--storm_cooldown <= 0) {
                storm_center = (int)(esp_random() % AQUA_WS2812_NUM_LEDS);
                storm_width = 3 + (int)(esp_random() % 5);
                storm_flash_frames = 5;
                storm_cooldown = 28 + (int)(esp_random() % 52); /* ~0.8s - 2.2s between flashes */
            }

            float flash_power = 0.0f;
            if (storm_flash_frames == 5 || storm_flash_frames == 3) flash_power = 1.0f;
            else if (storm_flash_frames == 4) flash_power = 0.25f;
            else if (storm_flash_frames == 2) flash_power = 0.55f;
            else if (storm_flash_frames == 1) flash_power = 0.20f;

            for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
                int r = sr, g = sg, b = sb;
                if (flash_power > 0.0f) {
                    int dist = abs(i - storm_center);
                    if (dist <= storm_width) {
                        float atten = 1.0f - ((float)dist / (float)(storm_width + 1));
                        int add = (int)(255.0f * flash_power * atten * (0.4f + 0.6f * (g_brightness / 100.0f)));
                        r = (r + add > 255) ? 255 : (r + add);
                        g = (g + add > 255) ? 255 : (g + add);
                        b = (b + add + 15 > 255) ? 255 : (b + add + 15);
                    }
                }
                uint8_t gr = s_gamma8[r];
                uint8_t gg = s_gamma8[g];
                uint8_t gb = s_gamma8[b];
                s_strip_buf[i * 3 + 0] = gg;
                s_strip_buf[i * 3 + 1] = gr;
                s_strip_buf[i * 3 + 2] = gb;
                if (i == storm_center) { mid_r = gr; mid_g = gg; mid_b = gb; }
            }
            ws2812_flush_frame(mid_r, mid_g, mid_b);

        } else if (strcmp(g_light_effect, AQUA_EFFECT_RAINBOW) == 0) {
            /* Rainbow Flow: slow silky 7-color aurora drift (~18-20s full 360 deg cycle, 7 deg/LED) */
            float base_hue = fmodf(frame * 0.55f, 360.0f);
            for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
                uint16_t h = ((uint16_t)(base_hue + i * 7.0f)) % 360;
                uint8_t rr = 0, gg = 0, bb = 0;
                hsv_to_rgb(h, 82, g_brightness, &rr, &gg, &bb);
                uint8_t gr = s_gamma8[rr];
                uint8_t ggg = s_gamma8[gg];
                uint8_t gb = s_gamma8[bb];
                s_strip_buf[i * 3 + 0] = ggg;
                s_strip_buf[i * 3 + 1] = gr;
                s_strip_buf[i * 3 + 2] = gb;
                if (i == AQUA_WS2812_NUM_LEDS / 2) { mid_r = gr; mid_g = ggg; mid_b = gb; }
            }
            ws2812_flush_frame(mid_r, mid_g, mid_b);

        } else if (strcmp(g_light_effect, AQUA_EFFECT_OCEAN) == 0) {
            /* Ocean Wave: dual sine waves in deep-sea cyan / turquoise / coral-indigo (Hue 185..245) */
            float t = frame * 0.08f;
            for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
                float w1 = sinf(t + i * 0.35f);
                float w2 = sinf(t * 0.65f - i * 0.22f);
                float mix = (w1 + w2) * 0.5f; /* -1 .. +1 */
                uint16_t h = (uint16_t)(215.0f + 30.0f * mix); /* 185 .. 245 */
                float b_mod = 0.825f + 0.175f * sinf(t * 1.15f + i * 0.45f); /* 0.65 .. 1.00 */
                uint16_t v = (uint16_t)(g_brightness * b_mod);
                if (v > 100) v = 100;
                uint8_t rr = 0, gg = 0, bb = 0;
                hsv_to_rgb(h, 88, v, &rr, &gg, &bb);
                uint8_t gr = s_gamma8[rr];
                uint8_t ggg = s_gamma8[gg];
                uint8_t gb = s_gamma8[bb];
                s_strip_buf[i * 3 + 0] = ggg;
                s_strip_buf[i * 3 + 1] = gr;
                s_strip_buf[i * 3 + 2] = gb;
                if (i == AQUA_WS2812_NUM_LEDS / 2) { mid_r = gr; mid_g = ggg; mid_b = gb; }
            }
            ws2812_flush_frame(mid_r, mid_g, mid_b);

        } else if (strcmp(g_light_effect, AQUA_EFFECT_SUNSET) == 0) {
            /* Sunset Glow: warm amber -> honey gold -> rose violet (Hue 335..360..35) drifting gently */
            float t = frame * 0.055f;
            for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
                float wave = sinf(t + i * 0.24f); /* -1 .. +1 */
                /* Map -1..+1 to -25..+35 deg wrapped around 0/360 => 335..360..35 */
                int raw_h = (int)(5.0f + 30.0f * wave);
                uint16_t h = (uint16_t)((raw_h + 360) % 360);
                float b_mod = 0.85f + 0.15f * cosf(t * 0.8f - i * 0.18f);
                uint16_t v = (uint16_t)(g_brightness * b_mod);
                if (v > 100) v = 100;
                uint8_t rr = 0, gg = 0, bb = 0;
                hsv_to_rgb(h, 88, v, &rr, &gg, &bb);
                uint8_t gr = s_gamma8[rr];
                uint8_t ggg = s_gamma8[gg];
                uint8_t gb = s_gamma8[bb];
                s_strip_buf[i * 3 + 0] = ggg;
                s_strip_buf[i * 3 + 1] = gr;
                s_strip_buf[i * 3 + 2] = gb;
                if (i == AQUA_WS2812_NUM_LEDS / 2) { mid_r = gr; mid_g = ggg; mid_b = gb; }
            }
            ws2812_flush_frame(mid_r, mid_g, mid_b);

        } else if (strcmp(g_light_effect, AQUA_EFFECT_SPARKLE) == 0) {
            /* Starlight Sparkle: calm tinted ambient base with soft twinkling crystal glints */
            if ((frame % 3) == 0) {
                int idx = (int)(esp_random() % AQUA_WS2812_NUM_LEDS);
                sparkle_lvl[idx] = 255;
            }
            for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
                if (sparkle_lvl[i] > 18) sparkle_lvl[i] -= 18;
                else sparkle_lvl[i] = 0;

                float sp = sparkle_lvl[i] / 255.0f;
                int r = (int)(base_r * 0.42f + (255.0f - base_r * 0.42f) * sp * (g_brightness / 100.0f));
                int g = (int)(base_g * 0.42f + (255.0f - base_g * 0.42f) * sp * (g_brightness / 100.0f));
                int b = (int)(base_b * 0.42f + (255.0f - base_b * 0.42f) * sp * (g_brightness / 100.0f));
                if (r > 255) r = 255;
                if (g > 255) g = 255;
                if (b > 255) b = 255;
                uint8_t gr = s_gamma8[r];
                uint8_t ggg = s_gamma8[g];
                uint8_t gb = s_gamma8[b];
                s_strip_buf[i * 3 + 0] = ggg;
                s_strip_buf[i * 3 + 1] = gr;
                s_strip_buf[i * 3 + 2] = gb;
                if (i == AQUA_WS2812_NUM_LEDS / 2) { mid_r = gr; mid_g = ggg; mid_b = gb; }
            }
            ws2812_flush_frame(mid_r, mid_g, mid_b);
        }

        frame++;
        vTaskDelay(pdMS_TO_TICKS(28)); /* ~35 FPS brisk & smooth animation */
    }

    s_effect_task = NULL;
    vTaskDelete(NULL);
}

static void aquarium_effect_sync_task(void)
{
    if (g_output_state && strcmp(g_light_effect, AQUA_EFFECT_STATIC) != 0) {
        if (s_effect_task == NULL) {
            xTaskCreate(aquarium_effect_task, "aqua_fx", 3072, NULL, 3, &s_effect_task);
        }
    }
}

static void ws2812_fade_to(uint8_t target_r, uint8_t target_g, uint8_t target_b, int fade_ms)
{
    if (fade_ms <= 25) {
        ws2812_write_instant(target_r, target_g, target_b);
        return;
    }

    int steps = fade_ms / 25;
    if (steps < 2) steps = 2;
    if (steps > 40) steps = 40;

    int start_r = s_cur_r;
    int start_g = s_cur_g;
    int start_b = s_cur_b;

    for (int i = 1; i <= steps; i++) {
        uint8_t nr = (uint8_t)(start_r + ((int)target_r - start_r) * i / steps);
        uint8_t ng = (uint8_t)(start_g + ((int)target_g - start_g) * i / steps);
        uint8_t nb = (uint8_t)(start_b + ((int)target_b - start_b) * i / steps);
        ws2812_write_instant(nr, ng, nb);
        vTaskDelay(pdMS_TO_TICKS(25));
    }
}

static esp_err_t aquarium_led_apply(int fade_ms)
{
    uint8_t r = 0, g = 0, b = 0;
    if (g_output_state) {
        hsv_to_rgb(g_hue, g_saturation, g_brightness, &r, &g, &b);
        r = s_gamma8[r];
        g = s_gamma8[g];
        b = s_gamma8[b];
    }

    ws2812_fade_to(r, g, b, fade_ms);
    return ESP_OK;
}

/* ==================== Network, BLE Provisioning & OTA Visual Indicator ====================
 * - BLE Provisioning (Blue breathing), BLE->Wi-Fi Connecting (Cyan chasing wave),
 *   Wi-Fi Cred Fail (Red-Orange 3x alert), Success (Emerald 2x pulse) & OTA (slow Violet breathing)
 *   drive BOTH the 24-LED aquarium strip (GPIO 4) and onboard LED (GPIO 8) so the user sees clear
 *   status even when the ESP32-C3 is sealed inside an enclosure box.
 * - Normal runtime Wi-Fi drop/reconnect ONLY touches onboard GPIO 8 so fish lighting never flickers. */
static bool is_strip_indicator_state(aqua_net_indicator_t st)
{
    return (st == AQUA_NET_IND_PROVISIONING ||
            st == AQUA_NET_IND_PROV_CONNECTING ||
            st == AQUA_NET_IND_PROV_FAIL ||
            st == AQUA_NET_IND_OTA_UPDATING);
}

static void net_indicator_task(void *arg)
{
    bool pulse_high = true;
    bool strip_used = false;
    float chase_pos = 0.0f;
    float chase_dir = 0.65f;

    while (g_net_ind_state == AQUA_NET_IND_PROVISIONING ||
           g_net_ind_state == AQUA_NET_IND_PROV_CONNECTING ||
           g_net_ind_state == AQUA_NET_IND_PROV_FAIL ||
           g_net_ind_state == AQUA_NET_IND_CONNECTING ||
           g_net_ind_state == AQUA_NET_IND_OTA_UPDATING) {

        if (g_net_ind_state == AQUA_NET_IND_OTA_UPDATING) {
            strip_used = true;
            uint16_t ota_bright = pulse_high ? 55 : 5;
            uint8_t r = 0, g = 0, b = 0;
            hsv_to_rgb(285, 100, ota_bright, &r, &g, &b); /* Slow Violet breathing */
            ws2812_fade_to(s_gamma8[r], s_gamma8[g], s_gamma8[b], 800);
            ws2812_board_write(s_gamma8[r], s_gamma8[g], s_gamma8[b]);
            pulse_high = !pulse_high;
            vTaskDelay(pdMS_TO_TICKS(200));

        } else if (g_net_ind_state == AQUA_NET_IND_PROVISIONING) {
            /* Waiting for QR / BLE setup: smooth Blue breathing on full 24-LED strip */
            strip_used = true;
            uint16_t prov_bright = pulse_high ? 65 : 8;
            uint8_t r = 0, g = 0, b = 0;
            hsv_to_rgb(230, 100, prov_bright, &r, &g, &b);
            ws2812_fade_to(s_gamma8[r], s_gamma8[g], s_gamma8[b], 600);
            ws2812_board_write(s_gamma8[r], s_gamma8[g], s_gamma8[b]);
            pulse_high = !pulse_high;
            vTaskDelay(pdMS_TO_TICKS(150));

        } else if (g_net_ind_state == AQUA_NET_IND_PROV_CONNECTING) {
            /* BLE Wi-Fi credentials received -> smooth Cyan chasing wave across all 3 sticks */
            strip_used = true;
            chase_pos += chase_dir;
            if (chase_pos >= (float)(AQUA_WS2812_NUM_LEDS - 1)) {
                chase_pos = (float)(AQUA_WS2812_NUM_LEDS - 1);
                chase_dir = -0.65f;
            } else if (chase_pos <= 0.0f) {
                chase_pos = 0.0f;
                chase_dir = 0.65f;
            }
            for (int i = 0; i < AQUA_WS2812_NUM_LEDS; i++) {
                float dist = fabsf((float)i - chase_pos);
                uint16_t br = 12;
                if (dist < 4.5f) {
                    br = (uint16_t)(12.0f + 78.0f * cosf((dist / 4.5f) * 1.5708f));
                }
                uint8_t r = 0, g = 0, b = 0;
                hsv_to_rgb(185, 100, br, &r, &g, &b); /* Cyan wave */
                s_strip_buf[i * 3 + 0] = s_gamma8[g];
                s_strip_buf[i * 3 + 1] = s_gamma8[r];
                s_strip_buf[i * 3 + 2] = s_gamma8[b];
            }
            uint8_t br_r = 0, br_g = 0, br_b = 0;
            hsv_to_rgb(185, 100, 55, &br_r, &br_g, &br_b);
            ws2812_flush_frame(s_gamma8[br_r], s_gamma8[br_g], s_gamma8[br_b]);
            vTaskDelay(pdMS_TO_TICKS(30));

        } else if (g_net_ind_state == AQUA_NET_IND_PROV_FAIL) {
            /* Wrong Wi-Fi password / failed join -> 3x Red-Orange alert then return to Blue BLE breathing */
            strip_used = true;
            uint8_t r = 0, g = 0, b = 0;
            hsv_to_rgb(8, 100, 75, &r, &g, &b);
            for (int k = 0; k < 3 && g_net_ind_state == AQUA_NET_IND_PROV_FAIL; k++) {
                ws2812_fade_to(s_gamma8[r], s_gamma8[g], s_gamma8[b], 200);
                ws2812_board_write(s_gamma8[r], s_gamma8[g], s_gamma8[b]);
                vTaskDelay(pdMS_TO_TICKS(200));
                ws2812_fade_to(0, 0, 0, 200);
                ws2812_board_write(0, 0, 0);
                vTaskDelay(pdMS_TO_TICKS(150));
            }
            if (g_net_ind_state == AQUA_NET_IND_PROV_FAIL) {
                g_net_ind_state = AQUA_NET_IND_PROVISIONING;
            }

        } else {
            /* Normal runtime Wi-Fi reconnect -> onboard GPIO 8 Cyan only (do not disturb aquarium strip) */
            uint16_t ind_bright = pulse_high ? 45 : 4;
            uint8_t r = 0, g = 0, b = 0;
            hsv_to_rgb(185, 100, ind_bright, &r, &g, &b);
            ws2812_board_write(s_gamma8[r], s_gamma8[g], s_gamma8[b]);
            pulse_high = !pulse_high;
            vTaskDelay(pdMS_TO_TICKS(450));
        }
    }

    if (g_net_ind_state == AQUA_NET_IND_CONNECTED_FLASH) {
        /* Gentle Emerald Green confirmation (2 pulses on full strip after BLE Provisioning / OTA) */
        uint8_t r = 0, g = 0, b = 0;
        hsv_to_rgb(145, 100, 70, &r, &g, &b);
        if (strip_used) {
            for (int k = 0; k < 2; k++) {
                ws2812_fade_to(s_gamma8[r], s_gamma8[g], s_gamma8[b], 250);
                ws2812_board_write(s_gamma8[r], s_gamma8[g], s_gamma8[b]);
                vTaskDelay(pdMS_TO_TICKS(220));
                ws2812_fade_to(0, 0, 0, 220);
                ws2812_board_write(0, 0, 0);
                vTaskDelay(pdMS_TO_TICKS(120));
            }
        } else {
            ws2812_board_write(s_gamma8[r], s_gamma8[g], s_gamma8[b]);
            vTaskDelay(pdMS_TO_TICKS(600));
        }
        g_net_ind_state = AQUA_NET_IND_NONE;
    }

    if (strip_used) {
        aquarium_led_apply(500);
    } else {
        ws2812_board_write(s_cur_r, s_cur_g, s_cur_b);
    }
    s_net_ind_task = NULL;
    vTaskDelete(NULL);
}

void app_light_set_net_indicator(aqua_net_indicator_t state)
{
    bool prev_strip = is_strip_indicator_state(g_net_ind_state);
    g_net_ind_state = state;
    if (state == AQUA_NET_IND_PROVISIONING ||
        state == AQUA_NET_IND_PROV_CONNECTING ||
        state == AQUA_NET_IND_PROV_FAIL ||
        state == AQUA_NET_IND_CONNECTING ||
        state == AQUA_NET_IND_CONNECTED_FLASH ||
        state == AQUA_NET_IND_OTA_UPDATING) {
        if (s_net_ind_task == NULL) {
            xTaskCreate(net_indicator_task, "net_ind", 2560, NULL, 3, &s_net_ind_task);
        }
    } else if (prev_strip) {
        aquarium_led_apply(500);
    } else {
        ws2812_board_write(s_cur_r, s_cur_g, s_cur_b);
    }
}

static void report_light_params_to_cloud(void)
{
    if (!light_device) return;

    /* Update params locally first, then send a single batched MQTT report to preserve MQTT budget */
    esp_rmaker_param_t *p = esp_rmaker_device_get_param_by_type(light_device, ESP_RMAKER_PARAM_POWER);
    if (p) esp_rmaker_param_update(p, esp_rmaker_bool(g_output_state));

    p = esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_BRIGHTNESS_NAME);
    if (p) esp_rmaker_param_update(p, esp_rmaker_int(g_brightness));

    p = esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_HUE_NAME);
    if (p) esp_rmaker_param_update(p, esp_rmaker_int(g_hue));

    p = esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_SATURATION_NAME);
    if (p) esp_rmaker_param_update(p, esp_rmaker_int(g_saturation));

    p = esp_rmaker_device_get_param_by_name(light_device, PARAM_AQUA_MODE);
    if (p) esp_rmaker_param_update(p, esp_rmaker_str(g_aqua_mode));

    esp_rmaker_report_updated_params();
}

static bool aqua_btn_debounce_ok(int64_t *last_us)
{
    int64_t now = esp_timer_get_time();
    if (now - *last_us < AQUA_BTN_DEBOUNCE_US) {
        return false;
    }
    *last_us = now;
    return true;
}

static void push_btn_cb(void *arg)
{
    static int64_t s_last_power_us = 0;
    if (!aqua_btn_debounce_ok(&s_last_power_us)) return;

    bool next_state = !g_output_state;
    ESP_DIAG_EVENT(TAG, "Button pressed -> Aquarium Light %s", next_state ? "ON" : "OFF");
    app_driver_set_state(next_state);
    if (light_device) {
        esp_rmaker_param_t *p = esp_rmaker_device_get_param_by_type(light_device, ESP_RMAKER_PARAM_POWER);
        if (p) {
            esp_rmaker_param_update_and_report(p, esp_rmaker_bool(next_state));
        }
    }
}

static void factory_reset_trigger(void *arg)
{
    ESP_DIAG_EVENT(TAG, "Factory reset triggered by button");
    esp_rmaker_factory_reset(0, REBOOT_DELAY);
}

static int64_t s_btn_power_down_us = 0;
static bool s_btn_power_reset_fired = false;

static void ext_btn_power_press_down_cb(void *arg)
{
    s_btn_power_down_us = esp_timer_get_time();
    s_btn_power_reset_fired = false;
}

/* External Power Button (GPIO 6) Hold 5s: Factory Reset -> BLE Provisioning (no need to open enclosure for BOOT pin) */
static void ext_btn_power_long_hold_cb(void *arg)
{
    if (s_btn_power_reset_fired) return;
    if ((esp_timer_get_time() - s_btn_power_down_us) >= 5000000LL) {
        s_btn_power_reset_fired = true;
        ESP_LOGW(TAG, "Ext Power Button (GPIO %d) held 5s -> Factory Reset to BLE Provisioning!", AQUA_BTN_BRIGHT_GPIO);
        ws2812_write_instant(0, 80, 220);
        factory_reset_trigger(NULL);
    }
}

/* External Button 1 (GPIO 5) Single Click: Cycle 7 Aquarium Modes */
static void ext_btn_mode_single_cb(void *arg)
{
    static int64_t s_last_mode_us = 0;
    if (!aqua_btn_debounce_ok(&s_last_mode_us)) return;

    static const char *modes[] = {
        AQUA_MODE_DAYLIGHT,
        AQUA_MODE_PLANT,
        AQUA_MODE_SUNRISE,
        AQUA_MODE_MOONLIGHT,
        AQUA_MODE_FEEDING,
        AQUA_MODE_MAINTENANCE,
        AQUA_MODE_ACCLIMATION
    };
    const int count = sizeof(modes) / sizeof(modes[0]);
    int next_idx = 0;
    for (int i = 0; i < count; i++) {
        if (strcmp(g_aqua_mode, modes[i]) == 0) {
            next_idx = (i + 1) % count;
            break;
        }
    }
    ESP_LOGI(TAG, "Ext Button 1 (GPIO %d) -> Mode: %s", AQUA_BTN_MODE_GPIO, modes[next_idx]);
    app_light_set_mode(modes[next_idx]);
}

/* External Button 1 (GPIO 5) Double Click: Cycle 8 WS2812B Natural Effects */
static void ext_btn_mode_double_cb(void *arg)
{
    static int64_t s_last_fx_us = 0;
    if (!aqua_btn_debounce_ok(&s_last_fx_us)) return;

    static const char *effects[] = {
        AQUA_EFFECT_STATIC,
        AQUA_EFFECT_SHIMMER,
        AQUA_EFFECT_CLOUD,
        AQUA_EFFECT_SPARKLE,
        AQUA_EFFECT_STORM,
        AQUA_EFFECT_OCEAN,
        AQUA_EFFECT_SUNSET,
        AQUA_EFFECT_RAINBOW
    };
    const int count = sizeof(effects) / sizeof(effects[0]);
    int next_idx = 0;
    for (int i = 0; i < count; i++) {
        if (strcmp(g_light_effect, effects[i]) == 0) {
            next_idx = (i + 1) % count;
            break;
        }
    }
    ESP_LOGI(TAG, "Ext Button 1 (GPIO %d) Double-Click -> Effect: %s", AQUA_BTN_MODE_GPIO, effects[next_idx]);
    app_light_set_effect(effects[next_idx]);
    if (light_device) {
        esp_rmaker_param_t *p = esp_rmaker_device_get_param_by_name(light_device, PARAM_LIGHT_EFFECT);
        if (p) esp_rmaker_param_update_and_report(p, esp_rmaker_str(effects[next_idx]));
    }
}

/* External Power Button (GPIO 6) Double Click: Step Brightness 25% -> 50% -> 75% -> 100% */
static void ext_btn_bright_double_cb(void *arg)
{
    static int64_t s_last_bright_us = 0;
    if (!aqua_btn_debounce_ok(&s_last_bright_us)) return;

    static const uint16_t levels[] = { 25, 50, 75, 100 };
    uint16_t next_b = 25;
    for (int i = 0; i < 4; i++) {
        if (g_brightness < levels[i]) {
            next_b = levels[i];
            break;
        }
    }
    ESP_LOGI(TAG, "Ext Power Button (GPIO %d) Double-Click -> Brightness: %d%%", AQUA_BTN_BRIGHT_GPIO, next_b);
    if (!g_output_state) {
        app_light_set_power(true);
    }
    app_light_set_brightness(next_b);
    report_light_params_to_cloud();
}

void app_driver_init(void)
{
    /* Default timezone to Vietnam (UTC+7) so Daily Timer & 24h Cycle work immediately after SNTP */
    setenv("TZ", "<+07>-7", 1);
    tzset();

    s_led_mutex = xSemaphoreCreateMutex();
    aqua_nvs_load();

    /* 1. Configure Onboard BOOT button (GPIO 9): 1-click Power, Long-press Factory Reset */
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

    /* 2. External Mode Button (GPIO 5 -> GND): 1-click Cycle Mode, 2-click Cycle Effect */
    button_config_t btn_mode_cfg = {
        .type = BUTTON_TYPE_GPIO,
        .gpio_button_config = {
            .gpio_num     = AQUA_BTN_MODE_GPIO,
            .active_level = 0,
        },
    };
    button_handle_t btn_mode_handle = iot_button_create(&btn_mode_cfg);
    if (btn_mode_handle) {
        iot_button_register_cb(btn_mode_handle, BUTTON_SINGLE_CLICK, ext_btn_mode_single_cb);
        iot_button_register_cb(btn_mode_handle, BUTTON_DOUBLE_CLICK, ext_btn_mode_double_cb);
    }

    /* 3. External Power Button (GPIO 6 -> GND): 1-click Power ON/OFF, 2-click Step Brightness, Hold 5s Factory Reset */
    button_config_t btn_bright_cfg = {
        .type = BUTTON_TYPE_GPIO,
        .gpio_button_config = {
            .gpio_num     = AQUA_BTN_BRIGHT_GPIO,
            .active_level = 0,
        },
    };
    button_handle_t btn_bright_handle = iot_button_create(&btn_bright_cfg);
    if (btn_bright_handle) {
        iot_button_register_cb(btn_bright_handle, BUTTON_PRESS_DOWN, ext_btn_power_press_down_cb);
        iot_button_register_cb(btn_bright_handle, BUTTON_SINGLE_CLICK, push_btn_cb);
        iot_button_register_cb(btn_bright_handle, BUTTON_DOUBLE_CLICK, ext_btn_bright_double_cb);
        iot_button_register_cb(btn_bright_handle, BUTTON_LONG_PRESS_HOLD, ext_btn_power_long_hold_cb);
    }

    ESP_LOGI(TAG, "Physical buttons ready: BOOT=GPIO%d, Mode=GPIO%d (1-click Mode / 2-click Effect), Power=GPIO%d (1-click ON/OFF / 2-click Bright / Hold 5s Reset)",
             LIGHT_BUTTON_GPIO, AQUA_BTN_MODE_GPIO, AQUA_BTN_BRIGHT_GPIO);

    /* Initialize External WS2812B 5V Strip (GPIO 4 via Hardware RMT XTAL 40MHz, 96 symbols) + Onboard Mirror (GPIO 8) */
    ESP_ERROR_CHECK(ws2812_strip_rmt_init(AQUA_WS2812_STRIP_GPIO));
    ESP_ERROR_CHECK(ws2812_board_gpio_init(LIGHT_GPIO_WS2812));
    ESP_LOGI(TAG, "WS2812B 5V Strip initialized via RMT XTAL-40MHz/96sym (DIN=GPIO%d, %d LEDs) + Onboard (GPIO%d)",
             AQUA_WS2812_STRIP_GPIO, AQUA_WS2812_NUM_LEDS, LIGHT_GPIO_WS2812);

    app_light_set_power(g_output_state);
}

int app_driver_set_state(bool state)
{
    if (g_output_state != state) {
        g_output_state = state;
        ESP_LOGI(TAG, "Aquarium Light %s", g_output_state ? "ON" : "OFF");
        app_light_set_power(g_output_state);
    }
    return ESP_OK;
}

bool app_driver_get_state(void) { return g_output_state; }
uint16_t app_light_get_brightness(void) { return g_brightness; }
uint16_t app_light_get_hue(void) { return g_hue; }
uint16_t app_light_get_saturation(void) { return g_saturation; }

esp_err_t app_light_set_power(bool power)
{
    bool state_changed = (g_output_state != power);
    g_output_state = power;
    aqua_nvs_save();
    esp_diag_variable_add_bool("light_power", power);
    if (power) {
        app_pm_lock_acquire();
    } else {
        /* Wait briefly for dynamic effect task to stop before fading OFF and entering Light Sleep */
        if (s_effect_task != NULL) {
            vTaskDelay(pdMS_TO_TICKS(40));
        }
        app_pm_lock_release();
    }
    if (light_device) {
        esp_rmaker_param_t *pm_param = esp_rmaker_device_get_param_by_name(light_device, "Power Mode");
        if (pm_param) {
            /* Update locally (0 MQTT budget); write_cb reports Power cleanly */
            esp_rmaker_param_update(pm_param,
                esp_rmaker_str(power ? "Performance (80MHz)" : "Optimize (LightSleep)"));
        }
    }
    esp_err_t err = aquarium_led_apply(state_changed ? 250 : 0);
    aquarium_effect_sync_task();
    return err;
}

esp_err_t app_light_set(uint32_t hue, uint32_t saturation, uint32_t brightness)
{
    g_hue = hue;
    g_saturation = saturation;
    g_brightness = brightness;
    aqua_nvs_save();
    return aquarium_led_apply(600);
}

esp_err_t app_light_set_brightness(uint16_t brightness)
{
    g_brightness = brightness;
    aqua_nvs_save();
    return aquarium_led_apply(0);
}

esp_err_t app_light_set_hue(uint16_t hue)
{
    g_hue = hue;
    strncpy(g_aqua_mode, AQUA_MODE_CUSTOM, sizeof(g_aqua_mode) - 1);
    aqua_nvs_save();
    return aquarium_led_apply(0);
}

esp_err_t app_light_set_saturation(uint16_t saturation)
{
    g_saturation = saturation;
    aqua_nvs_save();
    return aquarium_led_apply(0);
}

esp_err_t app_light_set_mode(const char *mode_name)
{
    if (!mode_name) return ESP_ERR_INVALID_ARG;

    strncpy(g_aqua_mode, mode_name, sizeof(g_aqua_mode) - 1);
    g_aqua_mode[sizeof(g_aqua_mode) - 1] = '\0';

    if (strcmp(mode_name, AQUA_MODE_DAYLIGHT) == 0) {
        g_hue = 200; g_saturation = 12; g_brightness = 95;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_PLANT) == 0) {
        g_hue = 310; g_saturation = 65; g_brightness = 90;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_SUNRISE) == 0) {
        g_hue = 24; g_saturation = 85; g_brightness = 55;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_MOONLIGHT) == 0) {
        g_hue = 225; g_saturation = 85; g_brightness = 45;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_MAINTENANCE) == 0) {
        g_hue = 0; g_saturation = 0; g_brightness = 100;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_ACCLIMATION) == 0) {
        g_hue = 195; g_saturation = 25; g_brightness = 35;
        app_light_set_power(true);
    } else if (strcmp(mode_name, AQUA_MODE_FEEDING) == 0) {
        g_hue = 42; g_saturation = 45; g_brightness = 30;
        g_output_state = true;
        app_pm_lock_acquire();
        aquarium_led_apply(250);
        vTaskDelay(pdMS_TO_TICKS(150));
        g_brightness = 80;
        aqua_nvs_save();
        aquarium_led_apply(400);
    } else {
        strncpy(g_aqua_mode, AQUA_MODE_CUSTOM, sizeof(g_aqua_mode) - 1);
        aqua_nvs_save();
        aquarium_led_apply(0);
    }

    esp_diag_variable_add_str("aqua_mode", g_aqua_mode);
    ESP_DIAG_EVENT(TAG, "Aquarium Mode -> %s (H:%d S:%d B:%d)", g_aqua_mode, g_hue, g_saturation, g_brightness);
    ESP_LOGI(TAG, "Aquarium Mode set to %s (H=%d, S=%d, B=%d)", g_aqua_mode, g_hue, g_saturation, g_brightness);
    report_light_params_to_cloud();
    return ESP_OK;
}

const char *app_light_get_mode(void) { return g_aqua_mode; }

esp_err_t app_light_set_effect(const char *effect_name)
{
    if (!effect_name) return ESP_ERR_INVALID_ARG;

    if (strcmp(effect_name, AQUA_EFFECT_SHIMMER) == 0 ||
        strcmp(effect_name, AQUA_EFFECT_CLOUD) == 0 ||
        strcmp(effect_name, AQUA_EFFECT_STORM) == 0 ||
        strcmp(effect_name, AQUA_EFFECT_RAINBOW) == 0 ||
        strcmp(effect_name, AQUA_EFFECT_OCEAN) == 0 ||
        strcmp(effect_name, AQUA_EFFECT_SUNSET) == 0 ||
        strcmp(effect_name, AQUA_EFFECT_SPARKLE) == 0) {
        strncpy(g_light_effect, effect_name, sizeof(g_light_effect) - 1);
    } else {
        strncpy(g_light_effect, AQUA_EFFECT_STATIC, sizeof(g_light_effect) - 1);
    }
    g_light_effect[sizeof(g_light_effect) - 1] = '\0';
    aqua_nvs_save();

    esp_diag_variable_add_str("light_effect", g_light_effect);
    ESP_DIAG_EVENT(TAG, "Light Effect -> %s", g_light_effect);
    ESP_LOGI(TAG, "Light Effect set to: %s", g_light_effect);

    if (strcmp(g_light_effect, AQUA_EFFECT_STATIC) == 0) {
        if (s_effect_task != NULL) {
            vTaskDelay(pdMS_TO_TICKS(50));
        }
        aquarium_led_apply(350);
    } else {
        if (!g_output_state) {
            app_light_set_power(true);
            if (light_device) {
                esp_rmaker_param_t *p = esp_rmaker_device_get_param_by_type(light_device, ESP_RMAKER_PARAM_POWER);
                if (p) esp_rmaker_param_update_and_report(p, esp_rmaker_bool(true));
            }
        } else {
            aquarium_effect_sync_task();
        }
    }
    return ESP_OK;
}

const char *app_light_get_effect(void) { return g_light_effect; }

esp_err_t app_light_set_daily_timer(const char *timer_str)
{
    if (!timer_str) return ESP_ERR_INVALID_ARG;

    char en_str[8] = {0};
    int on_h = 7, on_m = 0, off_h = 21, off_m = 0;
    if (sscanf(timer_str, "%7[^|]|%d:%d|%d:%d", en_str, &on_h, &on_m, &off_h, &off_m) == 5) {
        if (on_h >= 0 && on_h < 24 && on_m >= 0 && on_m < 60 &&
            off_h >= 0 && off_h < 24 && off_m >= 0 && off_m < 60) {
            g_timer_enabled = (strcmp(en_str, "ON") == 0);
            g_timer_on_min = (uint16_t)(on_h * 60 + on_m);
            g_timer_off_min = (uint16_t)(off_h * 60 + off_m);
            g_last_timer_minute = -1;
            aqua_nvs_save();

            char formatted[24];
            app_light_get_daily_timer(formatted, sizeof(formatted));
            esp_diag_variable_add_str("daily_timer", formatted);
            ESP_DIAG_EVENT(TAG, "Daily Timer updated -> %s", formatted);
            time_t now_t = 0;
            struct tm ti = {0};
            time(&now_t);
            localtime_r(&now_t, &ti);
            ESP_LOGI(TAG, "Daily Timer set: %s (Board time now: %02d:%02d:%02d)",
                     formatted, ti.tm_hour, ti.tm_min, ti.tm_sec);
            app_aquarium_timer_tick();
            return ESP_OK;
        }
    }
    ESP_LOGW(TAG, "Invalid Daily Timer format: %s (expected ON|HH:MM|HH:MM)", timer_str);
    return ESP_ERR_INVALID_ARG;
}

void app_light_get_daily_timer(char *buf, size_t buf_len)
{
    snprintf(buf, buf_len, "%s|%02d:%02d|%02d:%02d",
             g_timer_enabled ? "ON" : "OFF",
             g_timer_on_min / 60, g_timer_on_min % 60,
             g_timer_off_min / 60, g_timer_off_min % 60);
}

void app_aquarium_timer_tick(void)
{
    if (!g_timer_enabled) return;

    time_t now = 0;
    struct tm timeinfo = {0};
    time(&now);
    localtime_r(&now, &timeinfo);

    if (timeinfo.tm_year < (2020 - 1900)) return; /* SNTP not synced yet */

    int cur_min = timeinfo.tm_hour * 60 + timeinfo.tm_min;
    if (cur_min == g_last_timer_minute) return;

    if (cur_min == (int)g_timer_on_min) {
        g_last_timer_minute = cur_min;
        ESP_LOGI(TAG, "Daily Timer [%02d:%02d] -> Turning Aquarium Light ON", timeinfo.tm_hour, timeinfo.tm_min);
        ESP_DIAG_EVENT(TAG, "Daily Timer -> Light ON (%02d:%02d)", timeinfo.tm_hour, timeinfo.tm_min);
        app_light_set_power(true);
        report_light_params_to_cloud();
    } else if (cur_min == (int)g_timer_off_min) {
        g_last_timer_minute = cur_min;
        ESP_LOGI(TAG, "Daily Timer [%02d:%02d] -> Turning Aquarium Light OFF (Light Sleep)", timeinfo.tm_hour, timeinfo.tm_min);
        ESP_DIAG_EVENT(TAG, "Daily Timer -> Light OFF (%02d:%02d)", timeinfo.tm_hour, timeinfo.tm_min);
        app_light_set_power(false);
        report_light_params_to_cloud();
    }
}

esp_err_t app_light_set_auto_cycle(bool enabled)
{
    g_auto_cycle = enabled;
    g_last_cycle_phase = -1;
    aqua_nvs_save();
    esp_diag_variable_add_bool("auto_cycle", enabled);
    ESP_DIAG_EVENT(TAG, "Auto 24h Cycle -> %s", enabled ? "ENABLED" : "DISABLED");
    if (enabled) {
        app_aquarium_cycle_tick();
    }
    return ESP_OK;
}

bool app_light_get_auto_cycle(void) { return g_auto_cycle; }

void app_aquarium_cycle_tick(void)
{
    if (!g_auto_cycle) return;

    time_t now = 0;
    struct tm timeinfo = {0};
    time(&now);
    localtime_r(&now, &timeinfo);

    if (timeinfo.tm_year < (2020 - 1900)) return;

    int hour = timeinfo.tm_hour;
    int phase = 0;
    if (hour >= 6 && hour < 8) phase = 1;
    else if (hour >= 8 && hour < 17) phase = 2;
    else if (hour >= 17 && hour < 19) phase = 3;
    else if (hour >= 19 && hour < 22) phase = 4;
    else phase = 0;

    if (phase == g_last_cycle_phase) return;
    g_last_cycle_phase = phase;

    ESP_LOGI(TAG, "Auto 24h Cycle [%02d:%02d] -> Phase %d", timeinfo.tm_hour, timeinfo.tm_min, phase);
    switch (phase) {
    case 1: app_light_set_mode(AQUA_MODE_SUNRISE); break;
    case 2: app_light_set_mode(AQUA_MODE_PLANT); break;
    case 3: app_light_set_mode(AQUA_MODE_SUNRISE); break;
    case 4: app_light_set_mode(AQUA_MODE_MOONLIGHT); break;
    default:
        ESP_DIAG_EVENT(TAG, "Auto 24h Night -> Light OFF (Light Sleep)");
        app_light_set_power(false);
        report_light_params_to_cloud();
        break;
    }
}

void app_aquarium_get_lighting_str(char *buf, size_t buf_len)
{
    uint32_t total_min = g_on_seconds_today / 60;
    uint32_t hrs = total_min / 60;
    uint32_t mins = total_min % 60;
    snprintf(buf, buf_len, "%luh %02lum / 8h%s",
             (unsigned long)hrs, (unsigned long)mins,
             (total_min >= AQUA_ALGAE_LIMIT_MIN) ? " (!)" : "");
}

void app_aquarium_photoperiod_tick(uint32_t elapsed_sec)
{
    time_t now = 0;
    struct tm timeinfo = {0};
    time(&now);
    localtime_r(&now, &timeinfo);

    if (timeinfo.tm_year >= (2020 - 1900)) {
        if (g_last_day_of_year != -1 && timeinfo.tm_yday != g_last_day_of_year) {
            g_on_seconds_today = 0;
            g_algae_alert_sent = false;
            ESP_LOGI(TAG, "New day detected: Photoperiod counter reset to 0");
        }
        g_last_day_of_year = timeinfo.tm_yday;
    }

    if (g_output_state) {
        g_on_seconds_today += elapsed_sec;
    }

    uint32_t total_min = g_on_seconds_today / 60;
    esp_diag_metrics_add_uint("light_min_today", total_min);

    if (total_min >= AQUA_ALGAE_LIMIT_MIN && !g_algae_alert_sent) {
        g_algae_alert_sent = true;
        ESP_LOGW(TAG, "Photoperiod alert: Light ON >= 8h today (Algae bloom risk)");
        ESP_DIAG_EVENT(TAG, "Algae Guard Alert: Light ON >= 8h today");
        esp_rmaker_raise_alert("Aquarium Light: Da chieu sang >8h hom nay (canh bao reu hai)!");
    }
}
