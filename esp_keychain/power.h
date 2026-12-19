// power.h - deep sleep after a while out of range, timed wake-and-listen.
#pragma once

#include <Arduino.h>

#include "proximity.h"

namespace power {

bool wokeFromSleep();          // true if this boot is a timer wake from deep sleep
void scanOrSleep();            // listen window; returns if peer found, else sleeps again
void begin(uint32_t now);
void update(uint32_t now, Zone zone);

}  // namespace power
