# esp-keychain

Two paired ESP32-C3 keychains that sense each other over ESP-NOW and react with an OLED animation and 3 indicator LEDs (red, yellow, green). Both run the same firmware; only `DEVICE_ID` in `config.h` differs.

> Status: **device 0 built and working.** It boots, runs the display and LEDs, and its radio is searching for the other keychain, which is still to be built. Proximity between the two units isn't tested yet. See [Testing status](#testing-status).

## Repo layout

```
esp_keychain/            Arduino sketch folder (name matches the .ino)
  esp_keychain.ino       setup/loop, debug output
  config.h               DEVICE_ID, pins, thresholds, timings, modes
  proximity.h/.cpp       ESP-NOW beacons, RSSI filter, zones, clock sync, RSSI simulator
  display_anim.h/.cpp    OLED state machine and drawing
  leds.h/.cpp            red / yellow / green LED fades (PWM)
  power.h/.cpp           deep sleep after 5 min out of range, timed wake-and-listen
  themes.h               per-device sprites (lynx, swan), frame sequences, text
tools/png2xbm.py         convert PNG frames to sprite arrays for themes.h
tools/preview_sprites.py render themes.h sprites to a PNG for checking
sprites/                 editable PNG source for the sprites + OLED preview
```

## Hardware

| Part | Notes |
|---|---|
| Seeed Studio XIAO ESP32C3 | Onboard LiPo charger (BAT+/BAT- pads on the underside), USB-C for charging and programming, U.FL external antenna |
| 0.91" 128x32 OLED, SSD1306, I2C | Address assumed 0x3C, confirmed by the boot I2C scan |
| 3x plain 5 mm LEDs: red, yellow, green | One resistor each, see [LED resistors](#led-resistors) |
| 1S 3.7 V LiPo **with protection circuit (PCM)** | Always connected, no power switch. See [Sleep and battery](#sleep-and-battery) |
| Antenna | The one included with the XIAO. **Must be connected**, see notes |

### Wiring

| From | To | Notes |
|---|---|---|
| LiPo + | XIAO `BAT+` pad | Raw LiPo voltage, ~3.0 to 4.2 V |
| LiPo - | XIAO `BAT-` pad | |
| OLED `VCC` | XIAO `3V3` | Most SSD1306 modules accept 3.3 V; check yours |
| OLED `GND` | XIAO `GND` | |
| OLED `SDA` | `D7` (GPIO20) | The data pin |
| OLED `SCL` | `D10` (GPIO10) | The clock pin. Some modules label it `SCK` |
| `D1` (GPIO3) | Resistor -> **red** LED anode (long leg) | Red cathode (short leg, flat side of the rim) -> `GND` |
| `D5` (GPIO7) | Resistor -> **yellow** LED anode | Yellow cathode -> `GND` |
| `D4` (GPIO6) | Resistor -> **green** LED anode | Green cathode -> `GND` |

Notes:
- The LEDs run straight off the GPIO pins (3.3 V), so they don't touch the battery rail.
- The XIAO's `BAT+`/`BAT-` pads are on the underside. Tin them first, then solder thin wires on quickly so you don't overheat the board.
- **No power switch.** The battery stays connected and the firmware sleeps on its own (see [Sleep and battery](#sleep-and-battery)). It charges whenever USB is plugged in.
- The battery's protection circuit is what stops it being drained to damage if a keychain is forgotten for weeks, so don't skip it.
- A small JST pigtail between battery and pads is worth it: unplugging it is the only true "off", for storage or shipping.
- **Antenna:** the XIAO ESP32C3 uses an external antenna on a U.FL connector. Without it, range and RSSI will be very poor. Where the antenna sits in the case changes RSSI, so tune thresholds with the antenna in its final position.
- **Check the charge current** on the Seeed wiki against your cell. A common rule is to charge at no more than 1C (e.g. ≤ 250 mA for a 250 mAh cell). A cell much smaller than the charge current is a bad idea.
- OLED layout: with the OLED header standing next to the XIAO edge, its pins line up as `GND` -> XIAO `GND`, `VCC` -> `3V3`, `SCK` -> `D10`, `SDA` -> `D7`. `D9` and `D8` sit between them unused.
- Strapping pins on the XIAO ESP32C3 are `D0` (GPIO2), `D8` (GPIO8) and `D9` (GPIO9, also the **B** button). Nothing is wired to them.
- Don't put an LED on `D6` (GPIO21, UART TX). The chip's boot code drives that pin high at every reset and every sleep check-in, so the LED would flash.
- `D7` is the board's UART RX pin. It's free because the Serial Monitor runs over USB.
- If you trim the LED legs before soldering, mark the cathode first. The flat edge on the rim is the backup, but it's hard to see on some LEDs.

### LED resistors

**Values used in this build** (chosen by bench test on the actual LEDs):

| LED | Pin | Resistor | Bench result |
|---|---|---|---|
| Red | `D1` | 270 Ω | very bright at 100 Ω, so it behaves like a normal ~2 V red despite the 2.8 to 3.6 V listing |
| Yellow | `D5` | 270 Ω | good brightness |
| Green | `D4` | 100 Ω | dim but acceptable (high-Vf green) |

With these resistors green is the dimmest and yellow the brightest, so `config.h` turns the others down to match: `LED_RED_MAX 0.6`, `LED_YELLOW_MAX 0.35`, `LED_GREEN_MAX 1.0`. Adjust by eye. Software can only dim, so if green is still too weak next to the others, the fix is a smaller green resistor (68 Ω, or 47 Ω at the lowest).

**Faint green glint at power-up:** the chip likely holds the green pin (`D4`, GPIO6) weakly high for a moment during startup, before the firmware takes over. The firmware now drives the LED pins low first thing, which keeps it to a brief glint. If it still bothers you, or shows at every sleep check-in, add a **10 kΩ resistor from `D4` to `GND`**. That keeps the pin low during startup and doesn't affect normal use.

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
- Board package: **esp32 by Espressif Systems**, version **3.0.0 or newer**, including 4.x (the code uses the `esp_now_recv_info_t` receive callback introduced in 3.0). Built and tested with core 4.0.0.
- Board: **XIAO_ESP32C3**
- Tools menu: make sure **USB CDC On Boot** is **Enabled** if the option is shown. Leave other options at defaults.

### Libraries (Library Manager)

| Library Manager name | Author | Version | Why |
|---|---|---|---|
| U8g2 | oliver | 2.34 or newer | SSD1306 128x32 driver, full-buffer mode |

The LEDs use the esp32 core's built-in PWM (`ledcAttach` / `ledcWrite`, core 3.x API), so they need no library.

## Flashing

Do this once per keychain.

1. Open `esp_keychain/esp_keychain.ino` in Arduino IDE.
2. In `config.h` set `#define DEVICE_ID 0`.
   - Optional: copy `esp_keychain/local.h.example` to `esp_keychain/local.h` and put the recipient's name in it. See [Boot screen name](#boot-screen-name).
3. Select **Tools > Board > esp32 > XIAO_ESP32C3**, check **USB CDC On Boot: Enabled**, pick the port.
4. Plug in USB-C. While developing, set `SLEEP_ENABLE 0` in `config.h`: a sleeping board drops off USB and the upload can't find the port.
5. Upload. If the upload won't start or the port disappears (for example the board is asleep), hold **B** (BOOT), tap **R** (RESET), release **B**, then upload again.
6. Open the Serial Monitor at 115200 and check the boot lines: `# I2C devices: 0x3C` and `# esp_keychain DEVICE_ID=0`.
7. Put a label on this unit. Change `DEVICE_ID` to `1` and repeat with the second board.
8. For the final flash of both units, set `SLEEP_ENABLE 1`. Optionally set `DEBUG_SERIAL 0` and `DEBUG_I2C_SCAN 0` for quieter output.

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
10. **Sleep:** `SLEEP_AFTER_MS` (default 5 min), `SLEEP_INTERVAL_MS`, `SCAN_WINDOW_MS`. See [Sleep and battery](#sleep-and-battery) for the trade-off.
11. **LED blink speed:** `LED_RED_PERIOD_MS`, `LED_YELLOW_PERIOD_MS`, `LED_GREEN_PERIOD_MS` set one full on+off cycle for each. `LED_FADE 0` switches from smooth fades to a hard on/off blink.

Body blocking matters a lot at 2.4 GHz. Expect RSSI to shift by 10 dB or more depending on how the keychain is held, so leave generous gaps between thresholds.

## Behavior

| Zone | OLED | LEDs |
|---|---|---|
| OUT_OF_RANGE | dim idle sprite for `OLED_IDLE_BLANK_MS`, then panel off | all off |
| FAR | own sprite slow blink, 1 signal bar | **red** slow fade, 2.4 s cycle |
| NEAR | sprite with pulsing rings + contrast pulse, 2 bars | **yellow** fade, 1.2 s cycle |
| CLOSE | own + peer's sprite swaying with sparkles, theme message every 6 s | **green** fast fade, 0.5 s cycle |

After 5 minutes out of range the unit goes to sleep: OLED and LEDs off. It wakes by itself when the other keychain comes back in range (see below), straight into the animation with no boot screen.

Only one LED is lit at a time. At boot, red, yellow and green light in turn for `LED_BOOT_STEP_MS` (600 ms) each as a wiring check (`LED_BOOT_TEST`). The boot screen shows for `BOOT_SPLASH_MS` (4 s).

### Boot screen name

By default the boot screen shows the theme name (`LYNX` / `SWAN`) and the device ID. To show a person's name instead, without it ending up on GitHub:

1. Copy `esp_keychain/local.h.example` to `esp_keychain/local.h` (same folder as `config.h`).
2. Edit the two `BOOT_NAME` lines: the first is used when `DEVICE_ID` is 0, the second when it's 1. About 14 characters fit.
3. Upload as usual. `local.h` is listed in `.gitignore`, so git won't commit it.

Beacons go out every `BEACON_SLOW_MS` (500 ms) until the peer is heard, then every `BEACON_FAST_MS` (150 ms), with a small random jitter. In CLOSE, device 1 locks its animation clock to device 0's so both units animate in step, green LEDs included.

## Sleep and battery

There's no power switch. The keychains manage power themselves:

1. **Awake:** the radio listens continuously, so this is where the battery goes.
2. **Going to sleep:** after `SLEEP_AFTER_MS` (5 min) with the peer out of range, the OLED and LEDs turn off and the ESP32 goes into deep sleep.
3. **Checking in:** every `SLEEP_INTERVAL_MS` (30 s, randomly ±5 s) it wakes, beacons fast and listens for `SCAN_WINDOW_MS` (1.2 s).
4. **Waking up:** if it hears the other keychain at FAR strength or better, it stays awake and the animation starts. Otherwise it goes straight back to sleep.

A sleeping chip can't hear the radio, so this timed check-in is the only way to wake without a button. That makes two cases:

- **One keychain awake, one asleep:** the sleeping one notices within one check-in, at most ~35 s.
- **Both asleep:** they only find each other when their listen windows happen to overlap. The random ±5 s spread makes that happen eventually instead of never. With the defaults it takes about 6 min on average, sometimes longer.

### Current draw (estimates, to be measured)

| State | Estimate |
|---|---|
| Awake: ESP32-C3 with WiFi RX on | on the order of 80 mA (Espressif datasheet RX figures) |
| Awake: OLED 128x32 | a few mA up to ~20 mA depending on lit pixels, ~0 when off |
| Awake: LEDs | one at a time, ~5 mA peak, ~2 to 3 mA average while fading |
| Asleep between check-ins | tens of µA for the XIAO board, plus the OLED in standby. Not measured |
| Each check-in | ~1.2 s listening plus boot and radio start-up (guessing 0.3 to 0.5 s) at ~80 mA |

Awake comes to roughly 85 to 105 mA. Asleep, the check-ins dominate: with the defaults the radio is on about 5% of the time, so roughly **4 to 5 mA average**.

### Runtime on a 500 mAh cell (capacity x 0.8 / current)

| Setting | Average draw | Runtime | Both-asleep wake time (average) |
|---|---|---|---|
| Fully awake | ~95 mA | ~4 h | n/a |
| Asleep, `SLEEP_INTERVAL_MS 15000` | ~8.5 mA | ~2 days | ~1.5 min |
| Asleep, `SLEEP_INTERVAL_MS 30000` (default) | ~4.3 mA | ~4 days | ~6 min |
| Asleep, `SLEEP_INTERVAL_MS 60000` | ~2.2 mA | ~7 days | ~25 min |

Longer intervals save battery but take longer to notice each other. `SCAN_WINDOW_MS` scales both ways too: a longer window wakes faster and costs more. Measure actual draw with a multimeter in series with the battery, both awake and asleep, before settling on these.

The XIAO has no built-in battery voltage reading; a resistor divider into an analog pin could add a low-battery warning later.

### Choosing a cell

LiPo names give size: `503035` = 5.0 mm thick, 30 mm wide, 35 mm long. A matchbox is roughly 50 x 35 x 15 mm, so a ~500 mAh pouch (e.g. 503035 or 603040 class) is likely the largest that fits next to the board. Measure the box before ordering. The XIAO is about 21 x 17.5 mm. Buy one with a protection circuit (PCM). The XIAO has solder pads and no JST connector, so either solder the leads directly or add a small JST pigtail.

## Sprites and themes

Device 0 is a **lynx**, device 1 is a **swan**. Both are 32x32, 1-bit, facing right. In CLOSE the firmware mirrors the right-hand animal so the two face each other. At 32 px tall they fill the screen, so they don't bob in CLOSE.

![OLED preview](sprites/preview.png)

| Animation | Preview |
|---|---|
| Lynx: tail flicks up, ear tuft twitches, tail swishes low | ![lynx](sprites/anim_lynx.gif) |
| Swan: head dips, head reaches forward, water drifts | ![swan](sprites/anim_swan.gif) |
| CLOSE on device 0 / device 1 | ![close 0](sprites/close_device0.gif) ![close 1](sprites/close_device1.gif) |

| File | What it is |
|---|---|
| `sprites/lynx_base.png`, `swan_base_w0.png` | hand-edited base art |
| `sprites/lynx_tail_up.png`, `lynx_tail_low.png`, `lynx_ear.png` | lynx poses |
| `sprites/swan_<head>_w<n>.png` | swan poses: head `base` / `dip` / `fwd`, each with the water shifted 0, 2 or 4 px |
| `sprites/*.gif`, `preview.png` | previews of how they play on the OLED |

### Editing a sprite

1. Open the PNG in Piskel, Aseprite or Photoshop (pencil tool, no anti-aliasing). Keep it pure black on white, at most 32 px tall.
2. Save it, then regenerate the arrays:

   ```bash
   python3 tools/png2xbm.py sprite_lynx sprites/lynx_base.png sprites/lynx_tail_up.png sprites/lynx_tail_low.png sprites/lynx_ear.png
   ```

3. In `themes.h`, replace the `sprite_lynx_f0..f3` arrays with the output. Keep the file order the same as the `// lynx: f0 ...` legend above the arrays. Don't paste the generated `_frames[]` line; the frame order lives in `lynx_seq[]`.
4. If the size changed, update the width and height in the lynx `THEMES[]` entry.
5. Check it on a PC before flashing:

   ```bash
   python3 tools/preview_sprites.py esp_keychain/themes.h check.png --w 32 --h 32
   ```

6. Flash with `SIMULATE_RSSI 1` and type `-50` to see both animals together.

Both tools need Pillow: `pip install pillow`.

### Animation timing

Each theme has a frame sequence, e.g. `lynx_seq[]`, stepped every `frameMs` (250 ms, a 3 s loop for both). Frames can repeat, so a blink can show once per cycle instead of every other frame. Add or reorder entries there to change the rhythm.

### Adding a new theme

1. Draw frames and convert them as above.
2. Add a sequence array and a `Theme` entry to `THEMES[]`. Set `facesRight` to whichever way the art faces.
3. Point `SELF_THEME_INDEX` / `PEER_THEME_INDEX` in `config.h` at it. By default they follow `DEVICE_ID`.

## Testing status

### Verified on device 0

- Compiles and uploads with Arduino IDE 2 and esp32 core 4.0.0 (board: XIAO_ESP32C3).
- OLED found over I2C on `D10`/`D7`, with the boot screen, sprite animation and idle blanking working.
- LED boot test runs red, yellow, green in order on `D1`/`D5`/`D4`. Resistor values were picked by bench test on the actual LEDs.
- Radio starts and beacons. With the second unit not built yet, serial output reports no peer (`raw:-100`, zone OUT_OF_RANGE), as expected.

### Waiting on device 1

- Two-unit proximity: packets received, zones changing with distance, LED and animation per zone.
- RSSI thresholds (`RSSI_FAR_DBM` and the rest) are starting points until tuned with both units.
- Animation clock sync in CLOSE.
- Deep sleep and timed wake: wake latency, actual sleep current and whether the OLED stays off through sleep. The battery figures above are estimates until measured.
- Whether the faint green glint on `D4` also appears at every sleep check-in.

### Not yet checked

- Battery charging through the XIAO and behavior near empty.
- `CPU_FREQ_MHZ 80` with USB serial.

### Known limitation

- Each full OLED frame blocks for roughly 10 to 15 ms of I2C at 400 kHz. Radio receive runs in the WiFi task, so packets aren't lost, but the main loop pauses during the transfer.

## Credits

Hardware design, wiring, sprite art direction and editing, and testing by Vibraize Visuals. Most of the code and documentation was written with Claude (Anthropic's AI assistant) through Claude Code.
