// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "button.hpp"
#include "common.hpp"
#include "hid_mouse.hpp"
#include "mode.hpp"
#include "mouse_task.hpp"
#include "status_led.hpp"

static void start_task(TaskFunction_t fn, const char *name, uint32_t stack, UBaseType_t prio)
{
    if (xTaskCreate(fn, name, stack, nullptr, prio, nullptr) != pdPASS) {
        ESP_LOGE(LOG_TAG, "Failed to start task %s", name);
        ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    }
}

extern "C" void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    const motion_mode_t stored = mode_restore();
    button_init();
    led_init();

    ESP_LOGI(LOG_TAG, "USB init, mode=%s", mode_name(stored));
    hid_mouse_init();
    ESP_LOGI(LOG_TAG, "USB ready");

    start_task(mouse_task, "mouse", 4096, 5);
    start_task(button_task, "button", 3072, 4);
    start_task(led_task, "led", 3072, 3);
}
