// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#pragma once

#include <cstdint>

enum class press_t : uint8_t {
    NONE,
    SHORT,
    LONG,
};

struct debounce_t {
    uint32_t settle_ticks;
    uint32_t long_press_ticks;
    int stable;
    int candidate;
    uint32_t candidate_since;
    uint32_t press_start;
    bool pressed;
};

debounce_t debounce_init(int level, uint32_t now, uint32_t settle_ticks, uint32_t long_press_ticks);
press_t debounce_update(debounce_t &d, int level, uint32_t now);
