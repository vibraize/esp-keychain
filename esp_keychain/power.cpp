#include "power.h"

#include <esp_sleep.h>
#include <math.h>

#include "config.h"
#include "display_anim.h"
#include "leds.h"

// Still-sleep: with no motion sensor, "hasn't moved" is inferred from a steady
// signal (same zone, smoothed RSSI within STILL_BAND_DB) for STILL_SLEEP_MS.
// Defaults live here so a local config.h needs no new lines; override any of
// them in config.h or local.h.
#ifndef STILL_SLEEP_ENABLE
#define STILL_SLEEP_ENABLE 1
#endif
#ifndef STILL_SLEEP_MS
#define STILL_SLEEP_MS 600000UL      // 10 min of steady signal -> still-sleep
#endif
#ifndef STILL_BAND_DB
#define STILL_BAND_DB 4.0f           // RSSI wander allowed while still
#endif
#ifndef STILL_ADOPT_MS
#define STILL_ADOPT_MS 120000UL      // follow the peer into still-sleep if we've been steady this long
#endif
#ifndef STILL_WAKE_DELTA_DB
#define STILL_WAKE_DELTA_DB 8.0f     // while still-sleeping, wake if the signal changed this much
#endif
#ifndef STILL_MAX_MS
#define STILL_MAX_MS 7200000UL       // still-sleep expires after 2 h (then normal wake rules)
#endif
#ifndef STILL_ANNOUNCE_MS
#define STILL_ANNOUNCE_MS 600        // beacon the still flag this long before sleeping
#endif

namespace power {
namespace {

// Kept in RTC memory across deep sleep.
RTC_DATA_ATTR bool rtcStill = false;
RTC_DATA_ATTR float rtcStillRssi = 0;
RTC_DATA_ATTR uint32_t rtcStillElapsedMs = 0;

uint32_t lastInRangeMs = 0;
uint32_t stillSinceMs = 0;
float stillAnchor = -100;
Zone stillZone = ZONE_OUT_OF_RANGE;

[[noreturn]] void sleepNow(bool peripheralsUp) {
  if (peripheralsUp) {
    anim::sleep();
    leds::off();
  }
  int32_t jitter = random(-SLEEP_JITTER_MS, SLEEP_JITTER_MS + 1);
  uint64_t ms = (uint64_t)(SLEEP_INTERVAL_MS + jitter);
  if (rtcStill) rtcStillElapsedMs += (uint32_t)ms + millis();
  Serial.printf("# sleep %u ms%s\n", (unsigned)ms, rtcStill ? " (still)" : "");
  Serial.flush();
  esp_sleep_enable_timer_wakeup(ms * 1000ULL);
  esp_deep_sleep_start();
}

#if SLEEP_ENABLE && STILL_SLEEP_ENABLE && !SIMULATE_RSSI
[[noreturn]] void enterStillSleep(float rssi, const char* why) {
  rtcStill = true;
  rtcStillRssi = rssi;
  rtcStillElapsedMs = 0;
  Serial.printf("# still-sleep (%s), anchor %.1f dBm\n", why, rssi);
  // Tell the peer, so it follows instead of waking up to look for us.
  prox::setStillFlag(true);
  prox::setScanMode(true);
  uint32_t start = millis();
  while (millis() - start < STILL_ANNOUNCE_MS) {
    prox::update(millis());
    delay(5);
  }
  sleepNow(true);
}
#endif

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
  if (rtcStill && rtcStillElapsedMs >= STILL_MAX_MS) {
    rtcStill = false;  // expired: back to normal wake rules
    Serial.println("# still-sleep expired");
  }
  prox::setStillFlag(rtcStill);
  prox::setScanMode(true);
  uint32_t start = millis();
  bool heard = false;
  // Short blocking phase before loop() starts: OLED and LEDs aren't running yet.
  while (millis() - start < SCAN_WINDOW_MS) {
    prox::update(millis());
    if (prox::peerPresent() && prox::smoothedRssi() >= RSSI_FAR_DBM) {
      heard = true;
      if (!rtcStill) break;  // normal sleep: any peer in range wakes us
    }
    delay(5);
  }

  if (heard && rtcStill) {
    // Still-sleep: wake only if the signal changed, i.e. someone moved.
    float diff = fabsf(prox::smoothedRssi() - rtcStillRssi);
    if (diff < STILL_WAKE_DELTA_DB) sleepNow(false);
    Serial.printf("# wake: signal changed by %.1f dB\n", diff);
    rtcStill = false;
  }
  if (heard) {
    prox::setStillFlag(false);
    prox::setScanMode(false);
    Serial.println("# wake: peer in range");
    return;
  }
  sleepNow(false);
#endif
}

void begin(uint32_t now) {
  lastInRangeMs = now;
  stillSinceMs = now;
  rtcStill = false;
  prox::setStillFlag(false);
}

void update(uint32_t now, Zone zone) {
#if SLEEP_ENABLE && !SIMULATE_RSSI
  if (zone != ZONE_OUT_OF_RANGE) lastInRangeMs = now;
  if (now - lastInRangeMs >= SLEEP_AFTER_MS) sleepNow(true);

#if STILL_SLEEP_ENABLE
  float r = prox::smoothedRssi();
  if (zone == ZONE_OUT_OF_RANGE || zone != stillZone || fabsf(r - stillAnchor) > STILL_BAND_DB) {
    // Moved (or apart): restart the stillness timer around the current reading.
    stillZone = zone;
    stillAnchor = r;
    stillSinceMs = now;
    return;
  }
  uint32_t steadyFor = now - stillSinceMs;
  if (steadyFor >= STILL_SLEEP_MS) enterStillSleep(stillAnchor, "steady 10 min");
  // Peer just announced still-sleep and we've been steady too: follow it.
  if (prox::peerStill() && steadyFor >= STILL_ADOPT_MS) enterStillSleep(stillAnchor, "peer went still");
#endif
#else
  (void)now;
  (void)zone;
#endif
}

}  // namespace power
