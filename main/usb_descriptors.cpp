// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Bit & Pin

#include "usb_descriptors.hpp"

#include <cstring>

#include "class/hid/hid_device.h"
#include "sdkconfig.h"

#include "hid_report.hpp"

static constexpr uint16_t USB_BCD = 0x0200;
static constexpr bool HAS_SERIAL = sizeof(CONFIG_GHOST_USB_SERIAL) > 1;

static constexpr uint16_t HID_BCD = 0x0110;
static constexpr uint8_t HID_EP_IN = 0x81;
static constexpr uint8_t HID_EP_SIZE = 8;
static constexpr uint8_t EP_INTERVAL_FS = 10;
static constexpr uint8_t EP_INTERVAL_HS = 7;
static constexpr uint16_t CONFIG_TOTAL_LEN = TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN;
#if CONFIG_GHOST_HID_VENDOR_FEATURE
static constexpr bool HAS_VENDOR_FEATURE = true;
#else
static constexpr bool HAS_VENDOR_FEATURE = false;
#endif
static constexpr uint16_t VENDOR_FEATURE_LEN = 7;
#if CONFIG_GHOST_USB_REMOTE_WAKEUP
static constexpr uint8_t CONFIG_ATTRIBUTES = TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP;
#else
static constexpr uint8_t CONFIG_ATTRIBUTES = 0;
#endif

static_assert(CFG_TUD_ENDPOINT0_SIZE == CONFIG_GHOST_USB_EP0_SIZE,
              "the USB stack was not built with the configured endpoint 0 size");

static const tusb_desc_device_t s_device_descriptor = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = USB_BCD,
    .bDeviceClass = 0x00,
    .bDeviceSubClass = 0x00,
    .bDeviceProtocol = 0x00,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = CONFIG_GHOST_USB_VID,
    .idProduct = CONFIG_GHOST_USB_PID,
    .bcdDevice = CONFIG_GHOST_USB_BCD_DEVICE,
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = HAS_SERIAL ? 0x03 : 0x00,
    .bNumConfigurations = 0x01,
};

static const uint8_t s_hid_report_descriptor[] = {
    0x05, 0x01,
    0x09, 0x02,
    0xA1, 0x01,
    0x09, 0x01,
    0xA1, 0x00,
    0x05, 0x09,
    0x15, 0x00,
    0x25, 0x01,
    0x19, 0x01,
    0x29, 0x05,
    0x75, 0x01,
    0x95, 0x05,
    0x81, 0x02,
    0x95, 0x03,
    0x81, 0x03,
    0x05, 0x01,
    0x16, 0x01, 0xF8,
    0x26, 0xFF, 0x07,
    0x75, 0x0C,
    0x95, 0x02,
    0x09, 0x30,
    0x09, 0x31,
    0x81, 0x06,
    0x15, 0x81,
    0x25, 0x7F,
    0x09, 0x38,
    0x75, 0x08,
    0x95, 0x01,
    0x81, 0x06,
#if CONFIG_GHOST_HID_VENDOR_FEATURE
    0x06, 0x00, 0xFF,
    0x09, 0xA1,
    0x15, 0x00,
    0x26, 0xFF, 0x00,
    0x95, VENDOR_FEATURE_LEN,
    0xB1, 0x02,
#endif
    0xC0,
    0xC0,
};

static_assert(sizeof(s_hid_report_descriptor) == (HAS_VENDOR_FEATURE ? 76 : 62),
              "report descriptor size changed: check hid_report.hpp and the feature report");

#define MOUSE_CONFIG_DESCRIPTOR(ep_interval)                                                      \
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, CONFIG_TOTAL_LEN, CONFIG_ATTRIBUTES, 100),                                     \
    9, TUSB_DESC_INTERFACE, 0, 0, 1, TUSB_CLASS_HID, HID_SUBCLASS_BOOT, HID_ITF_PROTOCOL_MOUSE, 0, \
    9, HID_DESC_TYPE_HID, U16_TO_U8S_LE(HID_BCD), 0, 1,                                           \
    HID_DESC_TYPE_REPORT, U16_TO_U8S_LE(sizeof(s_hid_report_descriptor)),                         \
    7, TUSB_DESC_ENDPOINT, HID_EP_IN, TUSB_XFER_INTERRUPT, U16_TO_U8S_LE(HID_EP_SIZE), (ep_interval)

static const uint8_t s_config_descriptor[] = {
    MOUSE_CONFIG_DESCRIPTOR(EP_INTERVAL_FS)
};

#if (TUD_OPT_HIGH_SPEED)
static const uint8_t s_config_descriptor_hs[] = {
    MOUSE_CONFIG_DESCRIPTOR(EP_INTERVAL_HS)
};

static const tusb_desc_device_qualifier_t s_qualifier_descriptor = {
    .bLength = sizeof(tusb_desc_device_qualifier_t),
    .bDescriptorType = TUSB_DESC_DEVICE_QUALIFIER,
    .bcdUSB = USB_BCD,
    .bDeviceClass = 0x00,
    .bDeviceSubClass = 0x00,
    .bDeviceProtocol = 0x00,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .bNumConfigurations = 0x01,
    .bReserved = 0x00,
};
#endif

static const char *s_string_descriptor[] = {
    (const char[]){0x09, 0x04},
    CONFIG_GHOST_USB_MANUFACTURER,
    CONFIG_GHOST_USB_PRODUCT,
    CONFIG_GHOST_USB_SERIAL,
};

static constexpr int STRING_COUNT = sizeof(s_string_descriptor) / sizeof(s_string_descriptor[0]);

void usb_descriptors_apply(tinyusb_config_t &cfg)
{
    cfg.descriptor.device = &s_device_descriptor;
    cfg.descriptor.full_speed_config = s_config_descriptor;
    cfg.descriptor.string = s_string_descriptor;
    cfg.descriptor.string_count = HAS_SERIAL ? STRING_COUNT : STRING_COUNT - 1;
#if (TUD_OPT_HIGH_SPEED)
    cfg.descriptor.high_speed_config = s_config_descriptor_hs;
    cfg.descriptor.qualifier = &s_qualifier_descriptor;
#endif
}

extern "C" uint8_t const *tud_hid_descriptor_report_cb(uint8_t)
{
    return s_hid_report_descriptor;
}

extern "C" uint16_t tud_hid_get_report_cb(uint8_t, uint8_t, hid_report_type_t report_type, uint8_t *buffer,
                                          uint16_t reqlen)
{
    uint16_t len;
    if (report_type == HID_REPORT_TYPE_INPUT) {
        len = (tud_hid_get_protocol() == HID_PROTOCOL_BOOT) ? BOOT_REPORT_LEN : REPORT_LEN;
    } else if (HAS_VENDOR_FEATURE && report_type == HID_REPORT_TYPE_FEATURE) {
        len = VENDOR_FEATURE_LEN;
    } else {
        return 0;
    }
    const uint16_t n = reqlen < len ? reqlen : len;
    std::memset(buffer, 0, n);
    return n;
}

extern "C" void tud_hid_set_report_cb(uint8_t, uint8_t, hid_report_type_t, uint8_t const *, uint16_t)
{
}
