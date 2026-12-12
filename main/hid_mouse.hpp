// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#pragma once

#include "common.hpp"

void hid_mouse_init();
bool hid_mouse_connected();
bool hid_mouse_suspended();
bool hid_mouse_wake_host();
void emit_delta(point_t target, point_t &pos, int &wheel);
