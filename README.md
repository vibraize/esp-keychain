# esp-keychain

Two paired ESP32-C3 keychains that sense each other over ESP-NOW and react with an OLED animation and 3 indicator LEDs (red, yellow, green). Both run the same firmware; only `DEVICE_ID` in `config.h` differs.

> Status: firmware drafted, **not yet tested on hardware**. See [Untested](#untested--known-unknowns).

## Repo layout

```
esp_keychain/            Arduino sketch folder (name matches the .ino)
  esp_keychain.ino       setup/loop, debug output
  config.h               DEVICE_ID, pins, thresholds, timings, modes
  proximity.h/.cpp       ESP-NOW beacons, RSSI filter, zones, clock sync, RSSI simulator
  display_anim.h/.cpp    OLED state machine and drawing
  leds.h/.cpp            red / yellow / green LED fades (PWM)
  themes.h               per-device sprites and text
tools/png2xbm.py         convert PNG frames to sprite arrays for themes.h
```

## Hardware

| Part | Notes |
|---|---|
| Seeed Studio XIAO ESP32C3 | Onboard LiPo charger (BAT+/BAT- pads on the underside), USB-C for charging and programming, U.FL external antenna |
| 0.91" 128x32 OLED, SSD1306, I2C | Address assumed 0x3C, confirmed by the boot I2C scan |
| 3x plain 5 mm LEDs: red, yellow, green | One resistor each, see [LED resistors](#led-resistors) |
| 1S 3.7 V LiPo + 3 mm slide switch | See [Battery sizing](#battery-sizing) |
| Antenna | The one included with the XIAO. **Must be connected**, see notes |

### Wiring

| From | To | Notes |
|---|---|---|
| LiPo + | Slide switch | |
| Slide switch | **Switched rail** -> XIAO `BAT+` pad | Raw LiPo voltage, ~3.0 to 4.2 V |
| LiPo - | XIAO `BAT-` pad | Common ground for everything |
| OLED `VCC` | XIAO `3V3` | Most SSD1306 modules accept 3.3 V; check yours |
| OLED `GND` | XIAO `GND` | |
| OLED `SDA` | `D4` (GPIO6) | |
| OLED `SCL` | `D5` (GPIO7) | |
| `D1` (GPIO3) | Resistor -> **red** LED anode (long leg) | Red cathode (short leg, flat side of the rim) -> `GND` |
| `D2` (GPIO4) | Resistor -> **yellow** LED anode | Yellow cathode -> `GND` |
| `D3` (GPIO5) | Resistor -> **green** LED anode | Green cathode -> `GND` |

Notes:
- The LEDs run straight off the GPIO pins (3.3 V), so they don't touch the battery rail.
- The XIAO's `BAT+`/`BAT-` pads are on the underside. Tin them first, then solder thin wires on quickly so you don't overheat the board.
- **Charging goes through the switch.** With the switch off the battery is disconnected, so it won't charge from USB. Switch on to charge; the unit runs while charging.
- **Antenna:** the XIAO ESP32C3 uses an external antenna on a U.FL connector. Without it, range and RSSI will be very poor. Where the antenna sits in the case changes RSSI, so tune thresholds with the antenna in its final position.
- **Check the charge current** on the Seeed wiki against your cell. A common rule is to charge at no more than 1C (e.g. ≤ 250 mA for a 250 mAh cell). A cell much smaller than the charge current is a bad idea.
- Strapping pins on the XIAO ESP32C3 are `D0` (GPIO2), `D8` (GPIO8) and `D9` (GPIO9). Keep extra wiring off them.
- If you trim the LED legs before soldering, mark the cathode first. The flat edge on the rim is the backup, but it's hard to see on some LEDs.

### LED resistors

**Values used in this build** (chosen by bench test on the actual LEDs):

| LED | Pin | Resistor | Bench result |
|---|---|---|---|
| Red | `D1` | 270 Ω | very bright at 100 Ω, so it behaves like a normal ~2 V red despite the 2.8 to 3.6 V listing |
| Yellow | `D2` | 270 Ω | good brightness |
| Green | `D3` | 100 Ω | dim but acceptable (high-Vf green) |

Red will likely still look brightest. Balance it with `LED_RED_MAX` in `config.h` (try 0.4 to 0.6) rather than changing resistors.

The rest of this section explains how to size them if you swap LEDs.

Each LED gets one resistor between its GPIO pin and its anode (long leg). Size it with:

**R = (3.3 V − Vf) / I**

`Vf` is the LED's forward voltage, from its listing or a multimeter in diode mode. The values below aim for about 5 mA per LED. That's plenty for a 5 mm indicator, easy on the battery, and well inside what a GPIO pin can supply.

| LED | Typical Vf | Resistor | Current |
|---|---|---|---|
| Red | 1.8 to 2.0 V | **270 Ω** | ~5 mA |
| Yellow | 1.9 to 2.1 V | **270 Ω** | ~5 mA |
| Green, standard (yellow-green, ~565 to 570 nm) | 2.0 to 2.2 V | **220 Ω** | ~5 mA |
| Green, bright / "true" green (~520 to 525 nm) | 2.8 to 3.2 V | **68 to 100 Ω**, test first | 1 to 7 mA, varies a lot |
| Any LED listed at 2.8 to 3.6 V | 2.8 to 3.6 V | **100 Ω**, test first | a few mA, varies |

- **Which green you have matters.** Bright green LEDs need nearly all of the 3.3 V, so their brightness varies a lot from one LED to the next. They're also much more efficient, so 1 to 2 mA still looks bright. Start at 100 Ω and only go lower if it's too dim. Standard green is the easy choice.
- **Listed Vf is at full current.** Ranges like "2.8 to 3.6 V" are usually measured at 20 mA. At the few mA used here the real Vf is a bit lower, which is why these LEDs still light from a 3.3 V pin. Ones at the top of the range may be dim.
- **Test before soldering.** Wire XIAO `3V3` -> resistor -> LED -> `GND` on a breadboard (USB powered). Measure the voltage across the resistor: current = volts / ohms (e.g. 0.4 V across 100 Ω = 4 mA). Aim for roughly 2 to 6 mA, or whatever looks right.
- **Too dim?** Go down to 150 Ω on red and yellow (~9 mA). Keep each pin around 10 mA or less.
- **Matching brightness:** the colors won't look equally bright at the same current. Even them out in software with `LED_RED_MAX`, `LED_YELLOW_MAX` and `LED_GREEN_MAX` in `config.h` instead of swapping resistors.
- Any 1/4 W or 1/8 W through-hole resistor works. Each one only dissipates a few mW.
- The resistor can go on either leg, but putting it on the GPIO side keeps all three cathodes on one shared ground wire.

## Toolchain

- Arduino IDE 2.x
- Board package: **esp32 by Espressif Systems**, version **3.0.0 or newer** (the code uses the core 3.x `esp_now_recv_info_t` receive callback)
- Board: **XIAO_ESP32C3**
- Tools menu: make sure **USB CDC On Boot** is **Enabled** if the option is shown. Leave other options at defaults.

### Libraries (Library Manager)

| Library Manager name | Author | Minimum version | Why |
|---|---|---|---|
| U8g2 | oliver | 2.34.x | SSD1306 128x32 driver, full-buffer mode |

The minimum version is from memory and I couldn't check the current releases from here. **TODO:** once you install, write the exact version you used in this table so you can rebuild the same thing later.

The LEDs use the esp32 core's built-in PWM (`ledcAttach` / `ledcWrite`, core 3.x API), so they need no library.

## Flashing

Do this once per keychain.

1. Open `esp_keychain/esp_keychain.ino` in Arduino IDE.
2. In `config.h` set `#define DEVICE_ID 0`.
3. Select **Tools > Board > esp32 > XIAO_ESP32C3**, check **USB CDC On Boot: Enabled**, pick the port.
4. Plug in USB-C. The battery switch can be on or off.
5. Upload. If the upload won't start or the port disappears, hold **B** (BOOT), tap **R** (RESET), release **B**, then upload again.
6. Open the Serial Monitor at 115200 and check the boot lines: `# I2C devices: 0x3C` and `# esp_keychain DEVICE_ID=0`.
7. Put a label on this unit. Change `DEVICE_ID` to `1` and repeat with the second board.
8. When you're done with both, set `DEBUG_SERIAL 0` and `DEBUG_I2C_SCAN 0` if you want quieter output (optional).

## Testing with one board (SIMULATE_RSSI)

1. Set `SIMULATE_RSSI 1` in `config.h` and upload. The radio stays off.
2. Serial Monitor: 115200, line ending **Newline**.
3. Type a dBm value and press Enter, e.g. `-80` (FAR), `-65` (NEAR), `-50` (CLOSE). `60` also works and is read as `-60`.
4. Type `x` to stop the fake packets. After `PEER_TIMEOUT_MS` the unit should drop to OUT_OF_RANGE.
5. Set `SIMULATE_RSSI 0` again before the real flash.

Clock sync is skipped in simulation since there's no peer.

## Tuning guide

Use `DEBUG_SERIAL 1` and **Tools > Serial Plotter**. It plots `raw`, `smooth`, `zone` (drawn at its threshold dBm so it reads as a step line) and the three thresholds as flat lines.

1. **Fix TX power first.** `WIFI_TX_POWER_FIXED 1` with `WIFI_POWER_8_5dBm` keeps RSSI consistent between units. Raising power moves every threshold. 8.5 dBm is a conservative start that saves a bit of power; raise it if range is too short.
2. **Measure real distances.** Hold the units at the distances you want for FAR, NEAR and CLOSE, as they'll actually be carried (in hand, in a pocket, on keys). Read the `smooth` value for each.
3. **Set thresholds** `RSSI_FAR_DBM`, `RSSI_NEAR_DBM`, `RSSI_CLOSE_DBM` just below those readings.
4. **Flickering between zones:** raise `RSSI_HYST_DB` (5 to 8) or `ZONE_MIN_DWELL_MS`.
5. **Too sluggish:** raise `RSSI_EMA_ALPHA` (toward 0.5) or lower `RSSI_MEDIAN_N`.
6. **Too jumpy:** lower `RSSI_EMA_ALPHA` (0.2) or raise `RSSI_MEDIAN_N` (7 to 9). The median kills single-packet spikes, the EMA smooths the rest.
7. **Drops out too easily at range:** raise `PEER_TIMEOUT_MS`. With fast beacons at 150 ms, 2 s means ~13 missed packets in a row.
8. **Battery:** lower `LED_RED_MAX` / `LED_YELLOW_MAX` / `LED_GREEN_MAX`, shorten `OLED_IDLE_BLANK_MS`, try `CPU_FREQ_MHZ 80`. The radio uses far more than the LEDs either way.
9. **OLED upside down:** `OLED_FLIP 1`. **Wrong address:** set `OLED_I2C_ADDR` to what the boot scan prints.
10. **LED blink speed:** `LED_RED_PERIOD_MS`, `LED_YELLOW_PERIOD_MS`, `LED_GREEN_PERIOD_MS` set one full on+off cycle for each. `LED_FADE 0` switches from smooth fades to a hard on/off blink.

Body blocking matters a lot at 2.4 GHz. Expect RSSI to shift by 10 dB or more depending on how the keychain is held, so leave generous gaps between thresholds.

## Behavior

| Zone | OLED | LEDs |
|---|---|---|
| OUT_OF_RANGE | dim idle sprite for `OLED_IDLE_BLANK_MS`, then panel off | all off |
| FAR | own sprite slow blink, 1 signal bar | **red** slow fade, 2.4 s cycle |
| NEAR | sprite with pulsing rings + contrast pulse, 2 bars | **yellow** fade, 1.2 s cycle |
| CLOSE | own + peer's sprite swaying with sparkles, theme message every 6 s | **green** fast fade, 0.5 s cycle |

Only one LED is lit at a time. At boot, red, yellow and green light in turn as a wiring check (`LED_BOOT_TEST`).

Beacons go out every `BEACON_SLOW_MS` (500 ms) until the peer is heard, then every `BEACON_FAST_MS` (150 ms), with a small random jitter. In CLOSE, device 1 locks its animation clock to device 0's so both units animate in step, green LEDs included.

## Battery sizing

The ESP-NOW receiver is on continuously, which dominates current draw. Rough estimate, **to be measured**:

| Load | Estimate |
|---|---|
| ESP32-C3 with WiFi RX always on | on the order of 80 mA (Espressif datasheet RX figures) |
| OLED 128x32 | a few mA up to ~20 mA depending on lit pixels, ~0 when off |
| LEDs | one at a time, ~5 mA peak, ~2 to 3 mA average while fading |

Call it ~85 to 105 mA while active. Runtime ≈ capacity x 0.8 / current:

| LiPo | Runtime estimate |
|---|---|
| 250 mAh | ~2 h |
| 500 mAh | ~4 h |
| 1000 mAh | ~8 h |

LiPo names give size: `503035` = 5.0 mm thick, 30 mm wide, 35 mm long. A matchbox is roughly 50 x 35 x 15 mm, so a ~500 mAh pouch (e.g. 503035 or 603040 class) is likely the largest that fits next to the board. Measure the box before ordering. The XIAO is about 21 x 17.5 mm, and with no separate charger module there is more room for the cell. Buy one with a protection circuit (PCM). The XIAO has solder pads and no JST connector, so either solder the leads directly or add a small JST pigtail.

The slide switch is the real power saver: off in a bag, on when you want them to find each other. Measure actual draw with a multimeter in series with the switch before picking the final cell. The XIAO has no built-in battery voltage reading; a resistor divider into an analog pin can add one later.

## Adding a theme

1. Draw 1 or more frames as black-on-white PNGs, at most 32 px tall (24x24 is the placeholder size).
2. `pip install pillow`, then `python3 tools/png2xbm.py sprite_name frame0.png frame1.png`
3. Paste the output into `themes.h` and add a `Theme` entry to `THEMES[]`.
4. Point `SELF_THEME_INDEX` / `PEER_THEME_INDEX` in `config.h` at it. By default they follow `DEVICE_ID`.

## Untested / known unknowns

- Nothing has run on hardware. The code was syntax-checked on a PC with stub headers that copy the arduino-esp32 3.x (including the `ledcAttach` / `ledcWrite` PWM API) and U8g2 function signatures. That proves it's valid C++, not that the APIs behave as expected on the C3.
- Not compiled against the real esp32 core or libraries.
- OLED I2C address, panel orientation and whether contrast changes are visible on this module.
- `esp_wifi_set_channel` after `WiFi.mode(WIFI_STA)` without associating, which is the usual ESP-NOW pattern but unverified on this board.
- RSSI threshold values: starting points only.
- Calling `Wire.begin()` for the I2C scan before U8g2 calls it again (expected to only log a warning on core 3.x).
- Power path: XIAO battery charging, LEDs on the battery rail, behavior near empty.
- `CPU_FREQ_MHZ 80` with USB CDC.
- LED resistor values are calculated from typical forward voltages, not measured on your LEDs.
- Each full OLED frame blocks for roughly 10 to 15 ms of I2C at 400 kHz. Radio receive runs in the WiFi task, so packets aren't lost, but the loop does pause during the transfer.
