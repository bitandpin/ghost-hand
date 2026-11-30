// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#pragma once

#include <cstddef>
#include <cstdint>

#include "common.hpp"

constexpr size_t REPORT_LEN = 5;
constexpr size_t BOOT_REPORT_LEN = 3;
constexpr int AXIS_MAX = 2047;
constexpr int BOOT_AXIS_MAX = 127;
constexpr int WHEEL_MAX = 127;

inline void pack_report(int dx, int dy, int wheel, uint8_t out[REPORT_LEN])
{
    const uint16_t ux = static_cast<uint16_t>(clamp_int(dx, -AXIS_MAX, AXIS_MAX)) & 0x0FFF;
    const uint16_t uy = static_cast<uint16_t>(clamp_int(dy, -AXIS_MAX, AXIS_MAX)) & 0x0FFF;

    out[0] = 0x00;
    out[1] = static_cast<uint8_t>(ux & 0xFF);
    out[2] = static_cast<uint8_t>((ux >> 8) | ((uy & 0x0F) << 4));
    out[3] = static_cast<uint8_t>(uy >> 4);
    out[4] = static_cast<uint8_t>(clamp_int(wheel, -WHEEL_MAX, WHEEL_MAX));
}

inline void pack_boot_report(int dx, int dy, uint8_t out[BOOT_REPORT_LEN])
{
    out[0] = 0x00;
    out[1] = static_cast<uint8_t>(clamp_int(dx, -BOOT_AXIS_MAX, BOOT_AXIS_MAX));
    out[2] = static_cast<uint8_t>(clamp_int(dy, -BOOT_AXIS_MAX, BOOT_AXIS_MAX));
}

template <typename SendFn>
void drain_delta(point_t target, point_t &pos, int &wheel, int limit, SendFn send)
{
    while (true) {
        const int rem_x = target.x - pos.x;
        const int rem_y = target.y - pos.y;
        if (rem_x == 0 && rem_y == 0 && wheel == 0) {
            return;
        }

        const int step_x = clamp_int(rem_x, -limit, limit);
        const int step_y = clamp_int(rem_y, -limit, limit);
        if (!send(step_x, step_y, wheel)) {
            return;
        }
        pos.x += step_x;
        pos.y += step_y;
        wheel = 0;
    }
}

template <typename SendFn>
void drain_boot_delta(point_t target, point_t &pos, int &wheel, SendFn send)
{
    wheel = 0;
    drain_delta(target, pos, wheel, BOOT_AXIS_MAX, send);
}
