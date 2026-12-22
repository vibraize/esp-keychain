// leds.h - red / yellow / green indicator LEDs keyed to the proximity zone.
#pragma once

#include <Arduino.h>

#include "proximity.h"

namespace leds {

void begin(bool bootTest);  // bootTest = red/yellow/green wiring check (cold boot only)
void off();
// now = local millis(), clk = animation clock (synced to peer in CLOSE)
void update(uint32_t now, uint32_t clk, Zone zone);

}  // namespace leds
