// config.h - every tunable lives here. The only line that must differ between
// the two keychains is DEVICE_ID.
#pragma once

#include <Arduino.h>
#include <WiFi.h>

// ---------------------------------------------------------------------------
// Identity
// ---------------------------------------------------------------------------
#define DEVICE_ID 0            // 0 or 1. Flash one unit with each.
#define PEER_ID (1 - DEVICE_ID)

// Optional private settings, e.g. the name on the boot screen. local.h is
// git-ignored; copy local.h.example to local.h and edit it.
#if __has_include("local.h")
#include "local.h"
#endif

// Theme indices into THEMES[] (themes.h). Default: theme follows device ID.
#define SELF_THEME_INDEX DEVICE_ID
#define PEER_THEME_INDEX PEER_ID

// ---------------------------------------------------------------------------
// Modes
// ---------------------------------------------------------------------------
#define DEBUG_SERIAL 1         // 1 = print raw/smoothed RSSI + zone for Serial Plotter
#define DEBUG_PRINT_MS 100
#define DEBUG_I2C_SCAN 1       // 1 = list I2C devices at boot (confirms OLED address)

#define SIMULATE_RSSI 0        // 1 = radio off, RSSI comes from Serial input (see README)

// ---------------------------------------------------------------------------
// Pins: Seeed XIAO ESP32C3. GPIO numbers, silkscreen label in comments.
// Avoid strapping pins D0 (GPIO2), D8 (GPIO8), D9 (GPIO9).
// ---------------------------------------------------------------------------
#define PIN_SDA 20             // D7 (UART RX pin, free since Serial runs over USB)
#define PIN_SCL 10             // D10
#define PIN_LED_RED 3          // D1
#define PIN_LED_YELLOW 7       // D5
#define PIN_LED_GREEN 6        // D4
// Don't move an LED to D6 (GPIO21, UART TX): the boot ROM drives it high at
// every reset and sleep wake, which would flash the LED.

// ---------------------------------------------------------------------------
// OLED (SSD1306 128x32)
// ---------------------------------------------------------------------------
#define OLED_I2C_ADDR 0x3C     // 7-bit address. Unverified: check the boot I2C scan.
#define OLED_I2C_HZ 400000
#define OLED_FLIP 0            // 1 = rotate 180 deg if the module is mounted upside down
#define OLED_CONTRAST_MAX 255
#define OLED_CONTRAST_MIN 20   // low end of the NEAR pulse and the idle dim level
#define OLED_IDLE_BLANK_MS 3000 // OUT_OF_RANGE: dim idle sprite this long, then panel off. 0 = blank immediately
#define ANIM_FRAME_MS 50       // ~20 fps. Each full frame is ~512 B over I2C.
#define BOOT_SPLASH_MS 4000    // boot screen (name + sprite) time, cold boot only
#define NEAR_WALK_PX_PER_S 28  // NEAR: walking speed across the screen
#define CLOSE_GAP_PX 6         // CLOSE: space between the two sitting sprites

// ---------------------------------------------------------------------------
// LEDs: 3 plain 5 mm LEDs, GPIO -> resistor -> LED anode, cathode -> GND.
// One LED per zone: FAR = red, NEAR = yellow, CLOSE = green. Off when out of range.
// ---------------------------------------------------------------------------
#define LED_PWM_HZ 5000
#define LED_PWM_BITS 12        // 0..4095 duty, smooth low-end fades
#define LED_FRAME_MS 15
#define LED_FADE 1             // 1 = smooth fade in/out, 0 = hard on/off blink
#define LED_RED_PERIOD_MS 2400    // one full on+off cycle in FAR
#define LED_YELLOW_PERIOD_MS 1200 // NEAR
#define LED_GREEN_PERIOD_MS 500   // CLOSE
// Per-LED brightness cap, 0..1. Use these to even out the three colors and save battery.
// Green (100 ohm, high-Vf) is the dimmest, so red and yellow are turned down to match.
#define LED_RED_MAX 0.6f
#define LED_YELLOW_MAX 0.35f
#define LED_GREEN_MAX 1.0f
#define LED_BOOT_TEST 1        // 1 = light red, yellow, green in turn at boot (wiring check)
#define LED_BOOT_STEP_MS 600   // time each LED stays on during the boot test

// ---------------------------------------------------------------------------
// Radio / ESP-NOW
// ---------------------------------------------------------------------------
#define ESPNOW_CHANNEL 1       // both units must match (1-13)
#define PACKET_MAGIC 0xA7      // change to isolate from other builds of this firmware
#define WIFI_TX_POWER_FIXED 1  // 1 = force TX power below for consistent RSSI
#define WIFI_TX_POWER WIFI_POWER_8_5dBm
#define CPU_FREQ_MHZ 160       // 80 saves some power (WiFi needs >= 80). 160 is the core default.

#define BEACON_SLOW_MS 500     // no peer heard
#define BEACON_FAST_MS 150     // peer heard
#define BEACON_JITTER_MS 30    // random extra delay so both units don't stay in lockstep
#define PEER_TIMEOUT_MS 2000   // no packet for this long -> OUT_OF_RANGE
#define BEACON_SCAN_MS 100     // beacon rate during a sleep-wake listen window

// ---------------------------------------------------------------------------
// Sleep (no power switch, battery always connected). After SLEEP_AFTER_MS out
// of range the unit deep-sleeps. Every SLEEP_INTERVAL_MS (+/- SLEEP_JITTER_MS)
// it wakes, beacons and listens for SCAN_WINDOW_MS, and stays awake only if
// the peer is heard at FAR strength or better. See README "Sleep and battery".
// ---------------------------------------------------------------------------
#define SLEEP_ENABLE 1         // 0 while developing: deep sleep drops the USB serial port
#define SLEEP_AFTER_MS 300000UL // 5 min out of range
#define SLEEP_INTERVAL_MS 30000 // longer = better battery, slower to notice the peer
#define SLEEP_JITTER_MS 5000   // random spread so two sleeping units drift into each other's windows
#define SCAN_WINDOW_MS 1200    // listen time per wake

// ---------------------------------------------------------------------------
// RSSI filtering: median of last N, then EMA. N=1 disables median, alpha=1 disables EMA.
// ---------------------------------------------------------------------------
#define RSSI_MEDIAN_N 5        // 1..15
#define RSSI_EMA_ALPHA 0.35f   // 0..1, higher = faster/noisier

// ---------------------------------------------------------------------------
// Zones (dBm on the smoothed RSSI). Enter a zone at its threshold, leave it
// only after dropping RSSI_HYST_DB below.
// ---------------------------------------------------------------------------
#define RSSI_FAR_DBM -85
#define RSSI_NEAR_DBM -70
#define RSSI_CLOSE_DBM -55
#define RSSI_HYST_DB 5
#define ZONE_MIN_DWELL_MS 300  // min time in a zone before changing (timeout bypasses this)

// ---------------------------------------------------------------------------
// Animation sync. Device 0 is the clock leader; device 1 follows its clock in
// SYNC_MIN_ZONE and above so the green blink and sprite frames line up.
// ---------------------------------------------------------------------------
#define SYNC_ENABLE 1
#define SYNC_MIN_ZONE ZONE_CLOSE

// ---------------------------------------------------------------------------
#if DEVICE_ID != 0 && DEVICE_ID != 1
#error "DEVICE_ID must be 0 or 1"
#endif
#if SLEEP_JITTER_MS >= SLEEP_INTERVAL_MS
#error "SLEEP_JITTER_MS must be smaller than SLEEP_INTERVAL_MS"
#endif
#if RSSI_MEDIAN_N < 1 || RSSI_MEDIAN_N > 15
#error "RSSI_MEDIAN_N must be 1..15"
#endif
#if !(RSSI_FAR_DBM < RSSI_NEAR_DBM && RSSI_NEAR_DBM < RSSI_CLOSE_DBM)
#error "Zone thresholds must satisfy FAR < NEAR < CLOSE"
#endif
