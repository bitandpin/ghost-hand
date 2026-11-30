// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#pragma once

#include <cstdint>

enum class motion_mode_t : uint8_t {
    MICRO,
    DRIFT,
    FITTS,
    SCRIBBLE,
    BEZIER,
    RANDOM,
    OFF,
};

constexpr uint8_t MODE_COUNT = static_cast<uint8_t>(motion_mode_t::OFF) + 1;

constexpr motion_mode_t mode_next(motion_mode_t mode)
{
    return static_cast<motion_mode_t>((static_cast<uint8_t>(mode) + 1) % MODE_COUNT);
}

const char *mode_name(motion_mode_t mode);

motion_mode_t mode_get();
motion_mode_t mode_last_active();
void mode_set(motion_mode_t mode);

motion_mode_t mode_restore();
void mode_save();
