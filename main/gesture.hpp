// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#pragma once

#include <cstdint>

#include "common.hpp"
#include "mode.hpp"

constexpr int BEZIER_ORDER = 5;
constexpr int SCRIBBLE_MAX_POINTS = 8;

struct gesture_t {
    motion_mode_t mode;
    uint32_t duration_ms;
    uint32_t elapsed_ms;
    int wheel;

    point_t peak;

    float amp_x;
    float amp_y;
    float freq_x;
    float freq_y;
    float phase_x;
    float phase_y;

    point_t target;
    point_t overshoot;

    int npoints;
    point_t waypoints[SCRIBBLE_MAX_POINTS];
    float wend[SCRIBBLE_MAX_POINTS];

    float bpx[BEZIER_ORDER + 1];
    float bpy[BEZIER_ORDER + 1];
};

motion_mode_t pick_random_mode();
void gesture_start(gesture_t &g, motion_mode_t mode);
point_t gesture_target(const gesture_t &g, float t, bool tremor);
