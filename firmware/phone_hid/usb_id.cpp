// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#include "usb_id.h"
#include "esp32-hal-tinyusb.h"

extern "C" esp_err_t __real_tinyusb_init(tinyusb_device_config_t *config);

extern "C" esp_err_t __wrap_tinyusb_init(tinyusb_device_config_t *config) {
#if defined(PHONE_HID_OVERRIDE_USB_IDS)
  config->vid = PHONE_HID_USB_VID;
  config->pid = PHONE_HID_USB_PID;
#endif
  config->product_name = PHONE_HID_USB_PRODUCT;
  config->manufacturer_name = PHONE_HID_USB_MANUFACTURER;
  return __real_tinyusb_init(config);
}
