// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#pragma once

#include <cmath>
#include <cstdint>

#include "esp_random.h"

constexpr const char *LOG_TAG = "ghost-hand";

struct point_t {
    int x;
    int y;
};

inline bool is_origin(point_t p)
{
    return p.x == 0 && p.y == 0;
}

inline int32_t rand_range(int32_t lo, int32_t hi)
{
    return lo + static_cast<int32_t>(esp_random() % static_cast<uint32_t>(hi - lo + 1));
}

inline int clamp_int(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float clamp01(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline int round_int(float v)
{
    return static_cast<int>(std::lround(v));
}

inline float lerpf(float a, float b, float u)
{
    return a + (b - a) * u;
}

inline float min_jerk(float u)
{
    u = clamp01(u);
    return u * u * u * (10.0f + u * (-15.0f + 6.0f * u));
}
