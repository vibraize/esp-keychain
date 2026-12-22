#include "power.h"

#include <esp_sleep.h>

#include "config.h"
#include "display_anim.h"
#include "leds.h"

namespace power {
namespace {

uint32_t lastInRangeMs = 0;

[[noreturn]] void sleepNow(bool peripheralsUp) {
  if (peripheralsUp) {
    anim::sleep();
    leds::off();
  }
  int32_t jitter = random(-SLEEP_JITTER_MS, SLEEP_JITTER_MS + 1);
  uint64_t ms = (uint64_t)(SLEEP_INTERVAL_MS + jitter);
  Serial.printf("# sleep %u ms\n", (unsigned)ms);
  Serial.flush();
  esp_sleep_enable_timer_wakeup(ms * 1000ULL);
  esp_deep_sleep_start();
}

}  // namespace

bool wokeFromSleep() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 4
  // Core 4.x: bitmap of every wake cause (the single-cause call is deprecated).
  return esp_sleep_get_wakeup_causes() & (1UL << ESP_SLEEP_WAKEUP_TIMER);
#else
  return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
#endif
}

void scanOrSleep() {
#if SLEEP_ENABLE && !SIMULATE_RSSI
  prox::setScanMode(true);
  uint32_t start = millis();
  // Short blocking phase before loop() starts: OLED and LEDs aren't running yet.
  while (millis() - start < SCAN_WINDOW_MS) {
    prox::update(millis());
    if (prox::peerPresent() && prox::smoothedRssi() >= RSSI_FAR_DBM) {
      prox::setScanMode(false);
      Serial.println("# wake: peer in range");
      return;
    }
    delay(5);
  }
  sleepNow(false);
#endif
}

void begin(uint32_t now) {
  lastInRangeMs = now;
}

void update(uint32_t now, Zone zone) {
#if SLEEP_ENABLE && !SIMULATE_RSSI
  if (zone != ZONE_OUT_OF_RANGE) lastInRangeMs = now;
  if (now - lastInRangeMs >= SLEEP_AFTER_MS) sleepNow(true);
#else
  (void)now;
  (void)zone;
#endif
}

}  // namespace power
