// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#pragma once

#include <cstdint>

#include "common.hpp"

constexpr int HOME_SNAP_PX = 3;
constexpr int HOME_MIN_MS = 120;
constexpr int HOME_MAX_MS = 500;
constexpr float HOME_MS_PER_PX = 0.6f;

struct home_path_t {
    bool active;
    point_t start;
    uint32_t elapsed_ms;
    uint32_t duration_ms;
};

home_path_t home_start(point_t from);
point_t home_advance(home_path_t &home, uint32_t step_ms);
