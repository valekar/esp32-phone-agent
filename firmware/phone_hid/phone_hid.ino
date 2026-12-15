// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT

#include <esp_task_wdt.h>
#include <esp_mac.h>
#include <esp_heap_caps.h>
#include "USB.h"
#include "USBHIDMouse.h"
#include "USBHIDKeyboard.h"
#include "USBHIDConsumerControl.h"
#include "tusb.h"
#include "abs_mouse.h"
#include "ble_hid.h"
#include "ble_link.h"
#include "hid_dual.h"
#include "hid_mode.h"
#include "logbuf.h"
#include "version.h"
#include "src/hid/arbiter.h"
#include "src/hid/cmd_parse.h"
#include "src/hid/hid_reports.h"
#include "src/hid/hid_target.h"
#include "src/hid/pace.h"
#include "src/hid/type_budget.h"
#include <Preferences.h>

const int STEP = 10;
const int ABS_STEP = 245;
const int ABS_SETTLE_MS = 60;
const int STEP_MS = 8;
const int HOME_REPORTS = 25;
const int WATCHDOG_MS = 8000;
const long HOLD_MAX_MS = 60000;

DualMouse mouse;
DualKeyboard keyboard;
DualConsumer consumer;

static uint32_t restartAt = 0;
static uint32_t holdUntil = 0;
static uint32_t holdSession = 0;
static String deviceName = BOARD_NAME_TEXT;
static arb_state arb;

static int homeReportMs() { return hid_ble() ? 4 : 2; }
static int homeUpReports() { return hid_ble() ? 10 : HOME_REPORTS; }

static String boardName() {
  Preferences p;
  if (!p.begin("board", false)) return BOARD_NAME_TEXT;
#if defined(BOARD_NAME)
  if (!p.isKey("name") || p.getString("name") != BOARD_NAME_TEXT) p.putString("name", BOARD_NAME_TEXT);
  String name = BOARD_NAME_TEXT;
#elif defined(BOARD_NAME_RESET) && BOARD_NAME_RESET
  if (p.isKey("name")) p.remove("name");
  String name = BOARD_NAME_TEXT;
#else
  String name = p.isKey("name") ? p.getString("name") : String();
  if (!name.length()) name = BOARD_NAME_TEXT;
#endif
  p.end();
  return name;
}

static String boardSuffix() {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_BT);
  char b[5];
  snprintf(b, sizeof b, "%02X%02X", mac[4], mac[5]);
  return String(b);
}

static bool usbReady() {
  if (tud_suspended()) {
    tud_remote_wakeup();
    for (int i = 0; i < 50 && tud_suspended(); i++) delay(10);
  }
  return tud_mounted() && !tud_suspended();
}

static const char *usbState() {
  if (!tud_mounted()) return "off";
  return tud_suspended() ? "asleep" : "ok";
}

static const char *resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_TASK_WDT: case ESP_RST_INT_WDT: case ESP_RST_WDT: return "watchdog";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_SW: return "software";
    case ESP_RST_USB: return "usb";
    default: return "other";
  }
}

static void movePaced(long dx, long dy, int step = STEP) {
  pace_t p;
  pace_start(&p, dx, dy, step);
  int sx, sy;
  while (pace_next(&p, &sx, &sy)) {
    mouse.move(hid_clamp_rel(sx), hid_clamp_rel(sy));
    if (hid_ble() && !ble_hid_command_ok()) return;
    esp_task_wdt_reset();
    delay(STEP_MS);
  }
}

static bool pressCombo(String combo) {
  if (combo == "eject") {
    consumer.press(HID_CONSUMER_EJECT);
    delay(40);
    consumer.release();
    return true;
  }
  combo += '+';
  for (int i; (i = combo.indexOf('+')) >= 0; combo = combo.substring(i + 1)) {
    String tok = combo.substring(0, i);
    uint8_t c = hid_key_name_code(tok.c_str(), tok.length());
    if (!c) {
      keyboard.releaseAll();
      return false;
    }
    keyboard.press(c);
  }
  delay(30);
  keyboard.releaseAll();
  return true;
}

static String typeText(const String &s) {
  const int total = s.length();
  uint32_t started = millis();
  int typed = 0;
  esp_task_wdt_reset();
  for (int i = 0; i < total; i++) {
    int ok = 1;
    if (i > 0 && (i % TYPE_USB_EVERY) == 0) {
      ok = hid_ble() ? (ble_hid_ready() ? 1 : 0) : (usbReady() ? 1 : 0);
      esp_task_wdt_reset();
    }
    type_stop_t stop = type_before_char(i, (uint32_t)(millis() - started), ok);
    if (stop != TYPE_GO) {
      char reply[64];
      type_reply(reply, sizeof reply, typed, total, stop);
      return String(reply);
    }
    if (!keyboard.write((uint8_t)s[i]) && hid_ble()) {
      char reply[64];
      type_reply(reply, sizeof reply, typed, total, TYPE_STOP_ASLEEP);
      return String(reply);
    }
    esp_task_wdt_reset();
    typed++;
  }
  return "ok";
}

struct Recent {
  String id, reply;
};
static Recent recent[8];
static int recentNext;

static void keepReply(const String &id, const String &reply) {
  recent[recentNext] = {id, reply};
  recentNext = (recentNext + 1) % 8;
}

static String recentReply(const String &id) {
  if (!id.length() || id.indexOf(' ') >= 0) return "err usage: result ID";
  for (int i = 1; i <= 8; i++) {
    const Recent &r = recent[(recentNext - i + 8) % 8];
    if (r.id == id) return "ok " + r.reply;
  }
  return "err unknown id (not among the last 8 replies)";
}

static String statusJson(bool full) {
  char buf[512];
  HidStatusSnapshot snap{};
  snap.fw = FW_VERSION;
  snap.target = hid_target();
  snap.ble_transport = hid_ble();
  snap.abs_pointer = hid_is_android() ? true : hid_abs();
  snap.hid_ready = ble_hid_ready();
  snap.up_ms = millis();
  snap.rst = resetReason();
  snap.heap = (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  snap.psram = (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  snap.usb_state = usbState();
  snap.owner = arb_owner_name(arb_owner(ble_app_connected(), false));
  String fullName = deviceName + " " + boardSuffix();
  snap.name = fullName.c_str();
  snap.ble_mtu = ble_mtu();
  snap.ble_phy = ble_phy();
  snap.ble_peers = (unsigned)ble_peers();
  hid_format_status_json(buf, sizeof buf, &snap, full);
  return String(buf);
}

static String runHid(const String &line, const HidParsedCmd &pc) {
  if (pc.kind == CMD_PING) return "ok";
  if (pc.kind == CMD_PACE) return "ok " + String(PACE_VERSION);
  if (hid_ble() && !ble_hid_ready()) return "err Bluetooth HID not paired";
  if (!hid_ble() && !usbReady()) return "err phone usb asleep (unlock the phone)";

  switch (pc.kind) {
    case CMD_RESET:
      mouse.release(0xff);
      keyboard.releaseAll();
      consumer.release();
      holdUntil = 0;
      return "ok";
    case CMD_HOME: {
      long gap = pc.a > 0 ? pc.a : homeReportMs();
      long up = pc.b >= 0 ? pc.b : homeUpReports();
      if (pc.home_down) {
        for (int i = 0; i < HOME_REPORTS; i++) { mouse.move(-127, 0); delay(gap); }
        for (int i = 0; i < up; i++) { mouse.move(0, 127); delay(gap); }
      } else {
        for (int i = 0; i < HOME_REPORTS; i++) { mouse.move(-127, 0); delay(gap); }
        for (int i = 0; i < up; i++) { mouse.move(0, -127); delay(gap); }
      }
      return "ok";
    }
    case CMD_MOVE: {
      long dx = pc.a, dy = pc.b;
      if (hid_abs() && !hid_is_android()) {
        dx = constrain(dx, -AbsMouse::MAX_MOVE, AbsMouse::MAX_MOVE);
        dy = constrain(dy, -AbsMouse::MAX_MOVE, AbsMouse::MAX_MOVE);
      }
      movePaced(dx, dy, (int)pc.c);
      return "ok";
    }
    case CMD_ABS:
      if (!(hid_is_android() || hid_abs())) return "err unknown command";
      if (mouse.held()) mouse.glideTo(pc.a, pc.b, (int)pc.c, STEP_MS);
      else {
        mouse.moveTo(pc.a, pc.b);
        delay(ABS_SETTLE_MS);
      }
      return "ok";
    case CMD_PRESS:
      mouse.press(MOUSE_LEFT);
      holdUntil = 0;
      return "ok";
    case CMD_PRESS_FOR:
      holdSession = ble_hid_session();
      mouse.press(MOUSE_LEFT);
      holdUntil = millis() + (uint32_t)pc.a;
      if (!holdUntil) holdUntil = 1;
      return "ok";
    case CMD_RELEASE:
      mouse.release(MOUSE_LEFT);
      holdUntil = 0;
      return "ok";
    case CMD_FLICK: {
      long dx = pc.a, dy = pc.b;
      if (hid_abs() && !hid_is_android()) {
        dx = constrain(dx, -AbsMouse::MAX_MOVE, AbsMouse::MAX_MOVE);
        dy = constrain(dy, -AbsMouse::MAX_MOVE, AbsMouse::MAX_MOVE);
      }
      mouse.press(MOUSE_LEFT);
      movePaced(dx, dy, (int)pc.c);
      mouse.release(MOUSE_LEFT);
      holdUntil = 0;
      return "ok";
    }
    case CMD_CLICK:
      mouse.press(MOUSE_LEFT);
      delay(60);
      mouse.release(MOUSE_LEFT);
      holdUntil = 0;
      return "ok";
    case CMD_SCROLL:
      mouse.move(0, 0, (int8_t)pc.a, (int8_t)pc.b);
      return "ok";
    case CMD_TYPE:
      return typeText(line.substring(pc.arg_offset));
    case CMD_KEY:
      return pressCombo(line.substring(pc.arg_offset)) ? "ok" : "err unknown key";
    case CMD_HOMESCREEN:
      if (hid_ble()) return "err no Home key over Bluetooth HID: swipe up from the home bar";
      consumer.press(HID_AC_HOME);
      delay(40);
      consumer.release();
      return "ok";
    default:
      return "err unknown command";
  }
}

static String dispatchCommand(const String &line, const String &id) {
  HidParsedCmd pc;
  hid_parse_cmd(line.c_str(), &pc);
  if (!pc.valid) return String(pc.err ? pc.err : "err unknown command");

  if (pc.kind == CMD_STATUS) return statusJson(true);
  if (pc.kind == CMD_LOGS) return board_log_page(line.substring(pc.arg_offset));
  if (pc.kind == CMD_RESULT) return recentReply(line.substring(pc.arg_offset));
  if (pc.kind == CMD_UNPAIR) {
    ble_reply(id + " ok");
    ble_unpair();
    return "";
  }
  if (pc.kind == CMD_TARGET) {
    if (pc.target_query) return String("ok ") + hid_target_name(hid_target());
    if (!hid_target_save(pc.target_val)) return "err could not save target";
    restartAt = (millis() + 500) | 1;
    return String("ok ") + hid_target_name(pc.target_val) + ", restarting";
  }
  if (pc.kind == CMD_HIDMODE) {
    if (pc.mode_query) return String("ok ") + (hid_ble() ? "ble" : "usb");
    if (hid_is_android()) return "err hidmode is fixed to ble on android target";
    if (!hid_mode_save(pc.mode_val)) return "err could not save the mode";
    restartAt = (millis() + 500) | 1;
    return String("ok ") + (pc.mode_val ? "ble" : "usb") + ", restarting";
  }
  if (pc.kind == CMD_PTRMODE) {
    if (pc.mode_query) return String("ok ") + (hid_abs() ? "abs" : "rel");
    if (hid_is_android()) return "err ptrmode applies to ios target only";
    if (hid_ble() && pc.mode_val) return "err the absolute pointer is USB only on ios target";
    if (pc.mode_val == hid_abs()) return String("ok ") + (pc.mode_val ? "abs" : "rel");
    if (!hid_set_abs(pc.mode_val)) return "err could not save the pointer mode";
    restartAt = (millis() + 500) | 1;
    return String("ok ") + (pc.mode_val ? "abs" : "rel") + ", restarting";
  }

  if (hid_ble() && ble_cmd_stale() && pc.kind != CMD_PING && pc.kind != CMD_PACE) {
    return "err Bluetooth HID session changed";
  }
  String reply = runHid(line, pc);
  if (hid_ble() && !ble_hid_command_ok()) {
    holdUntil = 0;
    if (!reply.startsWith("err typed ")) reply = "err Bluetooth HID report failed";
  }
  int sp = line.indexOf(' ');
  String verb = sp < 0 ? line : line.substring(0, sp);
  arb_after(&arb, ARB_APP, verb.c_str(), reply == "ok");
  return reply;
}

void relayLine(const char *msg) {
  if (!ble_connected()) return;
  ble_reply(String("blog ") + millis() + " " + msg);
}

static void statusTask(void *) {
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    if (!ble_connected()) continue;
    String s = statusJson(true);
    if (s.length() > ble_mtu() - 3u) s = statusJson(false);
    ble_status(s);
  }
}

void setup() {
  hid_mode_load();
  Serial.begin(115200);
#if defined(DEBUG_SERIAL) && DEBUG_SERIAL
  for (int i = 0; i < 30 && !Serial; i++) delay(100);
#endif
  hid_dual_begin();
  mouse.begin();
  keyboard.begin();
  consumer.begin();
  USB.begin();

  esp_task_wdt_config_t wdt = {.timeout_ms = WATCHDOG_MS, .idle_core_mask = 0, .trigger_panic = true};
  esp_task_wdt_reconfigure(&wdt);
  esp_task_wdt_add(NULL);

  arb_init(&arb);
  deviceName = boardName();
  String advName = deviceName + " " + boardSuffix();
  ble_begin(advName);
  xTaskCreatePinnedToCore(statusTask, "status", 4096, NULL, 1, NULL, 1);

  board_log("boot %s fw %s target %s input %s", advName.c_str(), FW_VERSION, hid_target_name(hid_target()),
            hid_ble() ? "BLE" : "USB");
}

void loop() {
  static bool linked = false;
  static String serialBuf;
  esp_task_wdt_reset();

  if (hid_ble()) {
    const auto session = ble_hid_session();
    if (holdSession != session) holdUntil = 0;
    ble_hid_command_begin(session);
    ble_hid_poll(holdUntil != 0);
  }

  if (restartAt && (int32_t)(millis() - restartAt) >= 0) {
    board_log("restarting into updated target/input mode");
    delay(100);
    ESP.restart();
  }

  bool app = ble_app_connected();
  if (linked && !app) {
    if (arb_gone(&arb, ARB_APP)) {
      mouse.release(MOUSE_LEFT);
      holdUntil = 0;
    }
    keyboard.releaseAll();
  }
  linked = app;

  if (holdUntil && (int32_t)(millis() - holdUntil) >= 0) {
    mouse.release(MOUSE_LEFT);
    holdUntil = 0;
    arb_after(&arb, ARB_APP, "release", true);
  }

  // Non-blocking USB serial line reader for `<id> <command>` (e.g. `0 status`, `0 target android`).
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == '\r') continue;
    if (ch == '\n') {
      String line = serialBuf;
      serialBuf = "";
      line.trim();
      if (line.length()) {
        char idBuf[16];
        const char *rest = nullptr;
        if (!hid_split_frame(line.c_str(), idBuf, sizeof idBuf, &rest)) {
          Serial.println("0 err missing request id");
        } else if (strcmp(rest, "status") == 0) {
          Serial.println(String(idBuf) + " " + statusJson(true));
        } else {
          String reply = dispatchCommand(String(rest), String(idBuf));
          if (reply.length()) Serial.println(String(idBuf) + " " + reply);
        }
      }
      break;
    }
    if (serialBuf.length() < 512) serialBuf += ch;
  }

  String line;
  char who = FROM_APP;
  if (!ble_pop_cmd(line, who, 20)) return;
  char idBuf[16];
  const char *rest = nullptr;
  if (!hid_split_frame(line.c_str(), idBuf, sizeof idBuf, &rest)) {
    ble_reply("err missing request id");
    return;
  }
  String idStr(idBuf);
  String restStr(rest);
  String reply = dispatchCommand(restStr, idStr);
  if (reply.length()) {
    if (!restStr.startsWith("result")) keepReply(idStr, reply);
    ble_reply(idStr + " " + reply);
  }
}
