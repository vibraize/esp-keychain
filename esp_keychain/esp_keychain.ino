// esp_keychain - paired ESP32-C3 proximity keychains.
// Set DEVICE_ID in config.h before flashing each unit.

#include <esp_system.h>

#include "config.h"
#include "display_anim.h"
#include "leds.h"
#include "power.h"
#include "proximity.h"

// Why the chip last restarted. An unexpected boot screen means a reset; this says which kind.
static const char* resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "software restart";
    case ESP_RST_PANIC: return "CRASH (panic)";
    case ESP_RST_INT_WDT: return "CRASH (interrupt watchdog)";
    case ESP_RST_TASK_WDT: return "CRASH (task watchdog)";
    case ESP_RST_WDT: return "CRASH (watchdog)";
    case ESP_RST_DEEPSLEEP: return "wake from deep sleep";
    case ESP_RST_BROWNOUT: return "BROWNOUT (supply voltage dipped)";
    case ESP_RST_EXT: return "reset pin";
    case ESP_RST_USB: return "USB reset";
    default: return "other";
  }
}

#if DEBUG_SERIAL
// Map a zone onto the dBm axis so it plots as a step line next to the RSSI traces.
static int zoneToDbm(Zone z) {
  switch (z) {
    case ZONE_FAR: return RSSI_FAR_DBM;
    case ZONE_NEAR: return RSSI_NEAR_DBM;
    case ZONE_CLOSE: return RSSI_CLOSE_DBM;
    default: return -100;
  }
}

static void debugPrint(uint32_t now) {
  static uint32_t nextMs = 0;
  if ((int32_t)(now - nextMs) < 0) return;
  nextMs = now + DEBUG_PRINT_MS;
  // "label:value" pairs, Arduino IDE 2 Serial Plotter format.
  Serial.printf("raw:%d,smooth:%.1f,zone:%d,far:%d,near:%d,close:%d\n",
                prox::lastRawRssi(), prox::smoothedRssi(), zoneToDbm(prox::zone()),
                RSSI_FAR_DBM, RSSI_NEAR_DBM, RSSI_CLOSE_DBM);
}
#endif

void setup() {
  Serial.begin(115200);
  // No wait-for-Serial: on battery there is no host and the units must start anyway.
  bool sleepWake = power::wokeFromSleep();
  leds::begin(!sleepWake);  // first, so the LED pins are driven low as early as possible
  prox::begin();
  if (sleepWake) power::scanOrSleep();  // returns only if the peer is in range
  anim::begin(!sleepWake);
  power::begin(millis());
  Serial.printf("# esp_keychain DEVICE_ID=%d channel=%d\n", DEVICE_ID, ESPNOW_CHANNEL);
  Serial.printf("# reset reason: %s\n", resetReason());
}

void loop() {
  uint32_t now = millis();
  prox::update(now);
  Zone z = prox::zone();
  uint32_t clk = prox::animClock(now);
  anim::update(now, clk, z);
  leds::update(now, clk, z);
  power::update(now, z);
#if DEBUG_SERIAL
  debugPrint(now);
#endif
}
