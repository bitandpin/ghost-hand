// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "hid_mouse.hpp"

#include <cstdint>

#include "class/hid/hid_device.h"
#include "esp_err.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"

#include "hid_report.hpp"
#include "usb_descriptors.hpp"

void hid_mouse_init()
{
    tinyusb_config_t tusb_cfg = TINYUSB_DEFAULT_CONFIG();
    usb_descriptors_apply(tusb_cfg);
    ESP_ERROR_CHECK(tinyusb_driver_install(&tusb_cfg));
}

bool hid_mouse_connected()
{
    return tud_mounted();
}

bool hid_mouse_suspended()
{
    return tud_suspended();
}

bool hid_mouse_wake_host()
{
    return tud_remote_wakeup();
}

static bool send_report(int dx, int dy, int wheel)
{
    uint8_t report[REPORT_LEN];
    pack_report(dx, dy, wheel, report);
    return tud_hid_ready() && tud_hid_report(0, report, sizeof(report));
}

static bool send_boot_report(int dx, int dy, int)
{
    uint8_t report[BOOT_REPORT_LEN];
    pack_boot_report(dx, dy, report);
    return tud_hid_ready() && tud_hid_report(0, report, sizeof(report));
}

void emit_delta(point_t target, point_t &pos, int &wheel)
{
    if (tud_hid_get_protocol() == HID_PROTOCOL_BOOT) {
        drain_boot_delta(target, pos, wheel, send_boot_report);
    } else {
        drain_delta(target, pos, wheel, AXIS_MAX, send_report);
    }
}
