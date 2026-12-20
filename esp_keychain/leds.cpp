#include "leds.h"

#include "config.h"

namespace leds {
namespace {

struct Led {
  uint8_t pin;
  uint32_t periodMs;
  float maxLevel;
};

// Indexed by Zone - 1 (FAR, NEAR, CLOSE).
const Led LEDS[3] = {
  {PIN_LED_RED, LED_RED_PERIOD_MS, LED_RED_MAX},
  {PIN_LED_YELLOW, LED_YELLOW_PERIOD_MS, LED_YELLOW_MAX},
  {PIN_LED_GREEN, LED_GREEN_PERIOD_MS, LED_GREEN_MAX},
};

constexpr uint32_t DUTY_MAX = (1u << LED_PWM_BITS) - 1;

uint32_t bootMs = 0;
bool bootTestActive = false;
bool bootStarted = false;
uint32_t nextFrameMs = 0;
uint32_t lastDuty[3] = {UINT32_MAX, UINT32_MAX, UINT32_MAX};

// Perceptual level 0..1 -> PWM duty, with gamma so fades look even to the eye.
void setLevel(uint8_t i, float level) {
  level = constrain(level, 0.0f, 1.0f) * LEDS[i].maxLevel;
  uint32_t duty = (uint32_t)(powf(level, 2.2f) * DUTY_MAX + 0.5f);
  if (duty == lastDuty[i]) return;
  lastDuty[i] = duty;
  ledcWrite(LEDS[i].pin, duty);
}

// One on/off cycle per period: smooth 0->1->0 fade, or a 50% square blink.
float blink(uint32_t clk, uint32_t period) {
#if LED_FADE
  return 0.5f - 0.5f * cosf((clk % period) * (TWO_PI / period));
#else
  return (clk % period) < period / 2 ? 1.0f : 0.0f;
#endif
}

}  // namespace

void begin(bool bootTest) {
  for (uint8_t i = 0; i < 3; i++) {
    if (!ledcAttach(LEDS[i].pin, LED_PWM_HZ, LED_PWM_BITS)) {
      Serial.printf("# ledcAttach failed on GPIO%d\n", LEDS[i].pin);
    }
    setLevel(i, 0);
  }
  bootTestActive = bootTest && LED_BOOT_TEST;
}

void off() {
  for (uint8_t i = 0; i < 3; i++) setLevel(i, 0);
}

void update(uint32_t now, uint32_t clk, Zone zone) {
  if ((int32_t)(now - nextFrameMs) < 0) return;
  nextFrameMs = now + LED_FRAME_MS;

#if LED_BOOT_TEST
  // Start timing on the first update, not in begin(): OLED setup (I2C scan)
  // runs in between and would otherwise eat most of red's turn.
  if (!bootStarted) {
    bootStarted = true;
    bootMs = now;
  }
  if (bootTestActive && now - bootMs < 3 * LED_BOOT_STEP_MS) {
    // Red, yellow, green in turn: confirms each LED is wired to the right pin.
    uint8_t active = (now - bootMs) / LED_BOOT_STEP_MS;
    for (uint8_t i = 0; i < 3; i++) setLevel(i, i == active ? 1.0f : 0.0f);
    return;
  }
#endif

  for (uint8_t i = 0; i < 3; i++) {
    bool mine = (zone != ZONE_OUT_OF_RANGE) && (zone - 1 == i);
    setLevel(i, mine ? blink(clk, LEDS[i].periodMs) : 0.0f);
  }
}

}  // namespace leds
