// Copyright 2020 Espressif Systems (Shanghai) Co. Ltd.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef __APP_PRIVATE_H__
#define __APP_PRIVATE_H__

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "esp_rmaker_core.h"

#define DEFAULT_POWER       true
#define DEFAULT_HUE         200
#define DEFAULT_SATURATION  12
#define DEFAULT_BRIGHTNESS  85

/* Smart Aquarium Light Spectrum Modes */
#define AQUA_MODE_DAYLIGHT     "Daylight"
#define AQUA_MODE_PLANT        "Plant Growth"
#define AQUA_MODE_SUNRISE      "Sunrise/Sunset"
#define AQUA_MODE_MOONLIGHT    "Moonlight"
#define AQUA_MODE_FEEDING      "Feeding"
#define AQUA_MODE_MAINTENANCE  "Maintenance"
#define AQUA_MODE_ACCLIMATION  "Acclimation"
#define AQUA_MODE_CUSTOM       "Custom"

#define PARAM_AQUA_MODE        "Aquarium Mode"
#define PARAM_AUTO_CYCLE       "Auto 24h Cycle"
#define PARAM_LIGHTING_TODAY   "Lighting Today"
#define PARAM_LIGHT_EFFECT     "Light Effect"
#define PARAM_DAILY_TIMER      "Daily Timer"

/* Smart Aquarium Dynamic WS2812B Effects (8 modes) */
#define AQUA_EFFECT_STATIC     "Static"
#define AQUA_EFFECT_SHIMMER    "Water Shimmer"
#define AQUA_EFFECT_CLOUD      "Cloud Passing"
#define AQUA_EFFECT_STORM      "Thunderstorm"
#define AQUA_EFFECT_RAINBOW    "Rainbow Flow"
#define AQUA_EFFECT_OCEAN      "Ocean Wave"
#define AQUA_EFFECT_SUNSET     "Sunset Glow"
#define AQUA_EFFECT_SPARKLE    "Starlight Sparkle"

/* Network / Provisioning visual indicator states */
typedef enum {
    AQUA_NET_IND_NONE = 0,          /* Normal aquarium lighting */
    AQUA_NET_IND_PROVISIONING,      /* Full strip + onboard Blue breathing: waiting for phone BLE/QR */
    AQUA_NET_IND_PROV_CONNECTING,   /* Full strip + onboard Cyan chasing wave: BLE creds received, joining Wi-Fi */
    AQUA_NET_IND_PROV_FAIL,         /* Full strip + onboard Red-Orange 2x flash: Wi-Fi cred failed during BLE setup */
    AQUA_NET_IND_CONNECTING,        /* Onboard GPIO 8 Cyan only: normal Wi-Fi reconnect (never flickers fish tank) */
    AQUA_NET_IND_CONNECTED_FLASH,   /* Emerald confirmation pulse (full strip after BLE/OTA, onboard-only otherwise) */
    AQUA_NET_IND_OTA_UPDATING,      /* Full strip + onboard slow Violet breathing: Firmware OTA in progress */
} aqua_net_indicator_t;

extern esp_rmaker_device_t *light_device;

void app_driver_init(void);
int app_driver_set_state(bool state);
bool app_driver_get_state(void);

esp_err_t app_light_set(uint32_t hue, uint32_t saturation, uint32_t brightness);
esp_err_t app_light_set_power(bool power);
esp_err_t app_light_set_brightness(uint16_t brightness);
esp_err_t app_light_set_hue(uint16_t hue);
esp_err_t app_light_set_saturation(uint16_t saturation);

esp_err_t app_light_set_mode(const char *mode_name);
const char *app_light_get_mode(void);
esp_err_t app_light_set_effect(const char *effect_name);
const char *app_light_get_effect(void);
esp_err_t app_light_set_daily_timer(const char *timer_str);
void app_light_get_daily_timer(char *buf, size_t buf_len);
esp_err_t app_light_set_auto_cycle(bool enabled);
bool app_light_get_auto_cycle(void);
uint16_t app_light_get_brightness(void);
uint16_t app_light_get_hue(void);
uint16_t app_light_get_saturation(void);

void app_light_set_net_indicator(aqua_net_indicator_t state);
void app_aquarium_cycle_tick(void);
void app_aquarium_timer_tick(void);
void app_aquarium_photoperiod_tick(uint32_t elapsed_sec);
void app_aquarium_get_lighting_str(char *buf, size_t buf_len);

esp_err_t app_pm_init(void);
esp_err_t app_pm_lock_acquire(void);
esp_err_t app_pm_lock_release(void);

#endif /**< __APP_PRIVATE_H__ */
