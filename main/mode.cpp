// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "mode.hpp"

#include <atomic>

#include "esp_log.h"
#include "nvs.h"

#include "common.hpp"

static constexpr const char *NVS_NAMESPACE = "ghost_hand";
static constexpr const char *NVS_KEY_MODE = "mode";

static std::atomic<motion_mode_t> s_mode{motion_mode_t::MICRO};
static std::atomic<motion_mode_t> s_last_active{motion_mode_t::MICRO};

const char *mode_name(motion_mode_t mode)
{
    switch (mode) {
    case motion_mode_t::MICRO:    return "MICRO";
    case motion_mode_t::DRIFT:    return "DRIFT";
    case motion_mode_t::FITTS:    return "FITTS";
    case motion_mode_t::SCRIBBLE: return "SCRIBBLE";
    case motion_mode_t::BEZIER:   return "BEZIER";
    case motion_mode_t::RANDOM:   return "RANDOM";
    case motion_mode_t::OFF:      return "OFF";
    }
    return "?";
}

motion_mode_t mode_get()
{
    return s_mode.load(std::memory_order_relaxed);
}

motion_mode_t mode_last_active()
{
    return s_last_active.load(std::memory_order_relaxed);
}

void mode_set(motion_mode_t mode)
{
    s_mode.store(mode, std::memory_order_relaxed);
    if (mode != motion_mode_t::OFF) {
        s_last_active.store(mode, std::memory_order_relaxed);
    }
}

motion_mode_t mode_restore()
{
    motion_mode_t mode = motion_mode_t::MICRO;

    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) == ESP_OK) {
        uint8_t value = 0;
        if (nvs_get_u8(handle, NVS_KEY_MODE, &value) == ESP_OK && value < MODE_COUNT) {
            mode = static_cast<motion_mode_t>(value);
        }
        nvs_close(handle);
    }

    mode_set(mode);
    return mode;
}

void mode_save()
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(LOG_TAG, "Mode not saved: nvs_open failed (%s)", esp_err_to_name(err));
        return;
    }
    err = nvs_set_u8(handle, NVS_KEY_MODE, static_cast<uint8_t>(mode_get()));
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    if (err != ESP_OK) {
        ESP_LOGW(LOG_TAG, "Mode not saved: %s", esp_err_to_name(err));
    }
    nvs_close(handle);
}
