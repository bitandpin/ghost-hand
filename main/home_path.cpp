// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "home_path.hpp"

#include <cmath>

home_path_t home_start(point_t from)
{
    const float dist = std::hypot(static_cast<float>(from.x), static_cast<float>(from.y));
    home_path_t home = {};
    home.active = true;
    home.start = from;
    if (dist > HOME_SNAP_PX) {
        const int ms = HOME_MIN_MS + static_cast<int>(dist * HOME_MS_PER_PX);
        home.duration_ms = static_cast<uint32_t>(clamp_int(ms, HOME_MIN_MS, HOME_MAX_MS));
    }
    return home;
}

point_t home_advance(home_path_t &home, uint32_t step_ms)
{
    home.elapsed_ms += step_ms;
    const float u = (home.duration_ms > 0)
                    ? static_cast<float>(home.elapsed_ms) / static_cast<float>(home.duration_ms)
                    : 1.0f;
    const float s = 1.0f - min_jerk(u);
    return {round_int(static_cast<float>(home.start.x) * s), round_int(static_cast<float>(home.start.y) * s)};
}
