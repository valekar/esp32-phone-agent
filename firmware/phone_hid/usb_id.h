// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once

// Keep Espressif's default Arduino USB VID/PID unless explicitly overridden at build time.
#ifndef PHONE_HID_USB_VID
#define PHONE_HID_USB_VID 0x303A
#endif
#ifndef PHONE_HID_USB_PID
#define PHONE_HID_USB_PID 0x1001
#endif
#ifndef PHONE_HID_USB_PRODUCT
#define PHONE_HID_USB_PRODUCT "ESP32 Phone Agent"
#endif
#ifndef PHONE_HID_USB_MANUFACTURER
#define PHONE_HID_USB_MANUFACTURER "ESP32 Phone Agent"
#endif
