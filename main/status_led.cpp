// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "status_led.hpp"

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"

#include "common.hpp"
#include "mode.hpp"

static constexpr uint32_t LED_TICK_MS = 200;
static constexpr uint32_t LED_RMT_RESOLUTION_HZ = 10 * 1000 * 1000;
static constexpr int LED_MAX = 2;

struct rgb_t {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

static rgb_t mode_color(motion_mode_t m)
{
    switch (m) {
    case motion_mode_t::MICRO:    return {0, 16, 4};
    case motion_mode_t::DRIFT:    return {0, 10, 16};
    case motion_mode_t::FITTS:    return {6, 3, 16};
    case motion_mode_t::SCRIBBLE: return {16, 0, 11};
    case motion_mode_t::BEZIER:   return {16, 9, 0};
    case motion_mode_t::RANDOM:   return {16, 16, 16};
    case motion_mode_t::OFF:      return {0, 0, 0};
    }
    return {0, 0, 0};
}

static led_strip_handle_t s_led[LED_MAX];
static int s_led_pins[LED_MAX];
static int s_led_count = 0;

void led_init()
{
    const int candidates[LED_MAX] = {CONFIG_GHOST_LED_GPIO, CONFIG_GHOST_LED_GPIO_ALT};

    for (const int pin : candidates) {
        if (pin < 0 || (s_led_count > 0 && s_led_pins[0] == pin)) {
            continue;
        }
        if (!GPIO_IS_VALID_OUTPUT_GPIO(pin)) {
            ESP_LOGW(LOG_TAG, "Status LED disabled: GPIO %d is not a valid output", pin);
            continue;
        }
        if (pin == CONFIG_GHOST_BUTTON_GPIO) {
            ESP_LOGW(LOG_TAG, "Status LED disabled: GPIO %d is the mode button", pin);
            continue;
        }

        led_strip_config_t strip_cfg = {};
        strip_cfg.strip_gpio_num = pin;
        strip_cfg.max_leds = 1;
        strip_cfg.led_model = LED_MODEL_WS2812;
        strip_cfg.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;

        led_strip_rmt_config_t rmt_cfg = {};
        rmt_cfg.clk_src = RMT_CLK_SRC_DEFAULT;
        rmt_cfg.resolution_hz = LED_RMT_RESOLUTION_HZ;

        led_strip_handle_t handle = nullptr;
        const esp_err_t err = led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &handle);
        if (err != ESP_OK) {
            ESP_LOGW(LOG_TAG, "Status LED init failed on GPIO %d (%s)", pin, esp_err_to_name(err));
            continue;
        }
        s_led_pins[s_led_count] = pin;
        s_led[s_led_count] = handle;
        s_led_count++;
        ESP_LOGI(LOG_TAG, "Status LED on GPIO %d", pin);
    }
}

static void led_show(rgb_t color)
{
    for (int i = 0; i < s_led_count; i++) {
        esp_err_t err = led_strip_set_pixel(s_led[i], 0, color.r, color.g, color.b);
        if (err == ESP_OK) {
            err = led_strip_refresh(s_led[i]);
        }
        if (err != ESP_OK) {
            ESP_LOGW(LOG_TAG, "Status LED update failed on GPIO %d (%s)", s_led_pins[i],
                     esp_err_to_name(err));
        }
    }
}

void led_task(void *)
{
    motion_mode_t shown = static_cast<motion_mode_t>(MODE_COUNT);

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(LED_TICK_MS));

        const motion_mode_t mode = mode_get();
        if (mode == shown) {
            continue;
        }
        shown = mode;
        led_show(mode_color(mode));
    }
}
