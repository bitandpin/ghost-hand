// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "debounce.hpp"

debounce_t debounce_init(int level, uint32_t now, uint32_t settle_ticks, uint32_t long_press_ticks)
{
    debounce_t d = {};
    d.settle_ticks = settle_ticks;
    d.long_press_ticks = long_press_ticks;
    d.stable = level;
    d.candidate = level;
    d.candidate_since = now;
    return d;
}

press_t debounce_update(debounce_t &d, int level, uint32_t now)
{
    if (level != d.candidate) {
        d.candidate = level;
        d.candidate_since = now;
        return press_t::NONE;
    }
    if (d.candidate == d.stable || (now - d.candidate_since) < d.settle_ticks) {
        return press_t::NONE;
    }
    d.stable = d.candidate;

    if (d.stable == 0) {
        d.pressed = true;
        d.press_start = d.candidate_since;
        return press_t::NONE;
    }
    if (!d.pressed) {
        return press_t::NONE;
    }
    d.pressed = false;
    return (d.candidate_since - d.press_start) >= d.long_press_ticks ? press_t::LONG : press_t::SHORT;
}
