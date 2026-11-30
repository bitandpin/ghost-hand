// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "button.hpp"

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "common.hpp"
#include "debounce.hpp"
#include "mode.hpp"

static constexpr gpio_num_t BUTTON_GPIO = static_cast<gpio_num_t>(CONFIG_GHOST_BUTTON_GPIO);
static constexpr uint32_t POLL_MS = 10;
static constexpr uint32_t SETTLE_MS = 30;
static constexpr uint32_t LONG_PRESS_MS = 800;
static constexpr uint32_t SAVE_DELAY_MS = 2000;

void button_init()
{
    if (!GPIO_IS_VALID_GPIO(BUTTON_GPIO)) {
        ESP_LOGE(LOG_TAG, "Mode button GPIO %d does not exist on this chip", BUTTON_GPIO);
        ESP_ERROR_CHECK(ESP_ERR_INVALID_ARG);
    }

    gpio_config_t cfg = {};
    cfg.pin_bit_mask = BIT64(BUTTON_GPIO);
    cfg.mode = GPIO_MODE_INPUT;
    cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&cfg));
}

static void apply_press(press_t press)
{
    const motion_mode_t current = mode_get();
    motion_mode_t next;
    if (press == press_t::LONG) {
        next = (current == motion_mode_t::OFF) ? mode_last_active() : motion_mode_t::OFF;
    } else {
        next = mode_next(current);
    }

    mode_set(next);
    ESP_LOGI(LOG_TAG, "Mode: %s", mode_name(next));
}

void button_task(void *)
{
    debounce_t button = debounce_init(gpio_get_level(BUTTON_GPIO), xTaskGetTickCount(),
                                      pdMS_TO_TICKS(SETTLE_MS), pdMS_TO_TICKS(LONG_PRESS_MS));
    bool save_pending = false;
    TickType_t last_change = 0;

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
        const TickType_t now = xTaskGetTickCount();

        if (save_pending && (now - last_change) >= pdMS_TO_TICKS(SAVE_DELAY_MS)) {
            mode_save();
            save_pending = false;
        }

        const press_t press = debounce_update(button, gpio_get_level(BUTTON_GPIO), now);
        if (press != press_t::NONE) {
            apply_press(press);
            save_pending = true;
            last_change = now;
        }
    }
}
