// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "mouse_task.hpp"

#include <cstdint>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "common.hpp"
#include "gesture.hpp"
#include "hid_mouse.hpp"
#include "home_path.hpp"
#include "mode.hpp"

static constexpr int TICK_MS = 10;

static constexpr int IDLE_MIN_MS = 30000;
static constexpr int IDLE_MAX_MS = 90000;
static constexpr int MODE_SWITCH_DELAY_MS = 500;
[[maybe_unused]] static constexpr int WAKE_HOST_INTERVAL_MS = 5000;

static constexpr int RANDOM_BURST_MIN = 3;
static constexpr int RANDOM_BURST_MAX = 5;
static constexpr int RANDOM_GAP_MIN_MS = 400;
static constexpr int RANDOM_GAP_MAX_MS = 1000;

struct mouse_state_t {
    motion_mode_t mode;
    gesture_t gesture;
    home_path_t home;
    point_t pos;
    int wheel;
    bool drawing;
    int idle_left_ms;
    int burst_left;
};

static void begin_gesture(mouse_state_t &s)
{
    const bool random = s.mode == motion_mode_t::RANDOM;
    const motion_mode_t draw_mode = random ? pick_random_mode() : s.mode;
    if (random && s.burst_left == 0) {
        s.burst_left = rand_range(RANDOM_BURST_MIN, RANDOM_BURST_MAX);
    }

    gesture_start(s.gesture, draw_mode);
    s.wheel = s.gesture.wheel;
    s.drawing = true;

    const unsigned long ms = s.gesture.duration_ms;
    if (random) {
        ESP_LOGI(LOG_TAG, "RANDOM -> %s gesture, %lu ms (%d left)", mode_name(draw_mode), ms, s.burst_left);
    } else {
        ESP_LOGI(LOG_TAG, "%s gesture, %lu ms", mode_name(draw_mode), ms);
    }
}

static void finish_gesture(mouse_state_t &s)
{
    s.drawing = false;
    s.wheel = 0;
    if (s.mode == motion_mode_t::RANDOM && s.burst_left > 1) {
        s.burst_left--;
        s.idle_left_ms = rand_range(RANDOM_GAP_MIN_MS, RANDOM_GAP_MAX_MS);
    } else {
        s.burst_left = 0;
        s.idle_left_ms = rand_range(IDLE_MIN_MS, IDLE_MAX_MS);
    }
}

static void draw_step(mouse_state_t &s)
{
    gesture_t &g = s.gesture;
    const bool final_tick = g.elapsed_ms >= g.duration_ms;
    const float t = final_tick ? 1.0f : static_cast<float>(g.elapsed_ms) / static_cast<float>(g.duration_ms);

    emit_delta(gesture_target(g, t, !final_tick), s.pos, s.wheel);

    if (final_tick) {
        finish_gesture(s);
    } else {
        g.elapsed_ms += TICK_MS;
    }
}

static void home_step(mouse_state_t &s)
{
    if (!s.home.active) {
        s.home = home_start(s.pos);
    }
    int no_wheel = 0;
    emit_delta(home_advance(s.home, TICK_MS), s.pos, no_wheel);
    if (is_origin(s.pos)) {
        s.home.active = false;
    }
}

static void mouse_step(mouse_state_t &s)
{
    const motion_mode_t mode = mode_get();
    if (mode != s.mode) {
        s.mode = mode;
        s.drawing = false;
        s.wheel = 0;
        s.burst_left = 0;
        s.idle_left_ms = MODE_SWITCH_DELAY_MS;
    }

    if (!s.drawing && !is_origin(s.pos)) {
        home_step(s);
        return;
    }
    s.home.active = false;

    if (s.mode == motion_mode_t::OFF) {
        return;
    }

    if (!s.drawing) {
        if (s.idle_left_ms > 0) {
            s.idle_left_ms -= TICK_MS;
            return;
        }
        begin_gesture(s);
    }
    draw_step(s);
}

void mouse_task(void *)
{
    mouse_state_t s = {};
    s.mode = mode_get();
    [[maybe_unused]] int suspended_ms = 0;
    [[maybe_unused]] bool woke_host = false;

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(TICK_MS));

        if (!hid_mouse_connected()) {
            const motion_mode_t mode = s.mode;
            s = {};
            s.mode = mode;
            continue;
        }
        if (hid_mouse_suspended()) {
#if CONFIG_GHOST_WAKE_HOST
            suspended_ms += TICK_MS;
            if (suspended_ms >= WAKE_HOST_INTERVAL_MS) {
                suspended_ms = 0;
                if (mode_get() != motion_mode_t::OFF && hid_mouse_wake_host()) {
                    ESP_LOGI(LOG_TAG, "Host is suspended, sent remote wakeup");
                    woke_host = true;
                }
            }
#endif
            continue;
        }
        suspended_ms = 0;
        // A host woken by the device needs input soon, or it may go back to sleep.
        if (woke_host) {
            woke_host = false;
            if (!s.drawing && s.idle_left_ms > MODE_SWITCH_DELAY_MS) {
                s.idle_left_ms = MODE_SWITCH_DELAY_MS;
            }
        }
        mouse_step(s);
    }
}
