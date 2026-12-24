#include "display_anim.h"

#include <U8g2lib.h>
#include <Wire.h>

#include "config.h"
#include "themes.h"

// CLOSE greeting. Defaults live here so a local config.h needs no new lines;
// override any of them in config.h or local.h.
#ifndef CLOSE_MSG_MS
#define CLOSE_MSG_MS 2000            // how long the greeting shows on arrival
#endif
#ifndef CLOSE_MSG_COOLDOWN_MS
#define CLOSE_MSG_COOLDOWN_MS 60000  // must be out of CLOSE this long before it greets again
#endif
#ifndef CLOSE_MSG_REPEAT_MS
#define CLOSE_MSG_REPEAT_MS 0        // >0 also repeats it every N ms while CLOSE; 0 = arrival only
#endif

static_assert(SELF_THEME_INDEX < THEME_COUNT && PEER_THEME_INDEX < THEME_COUNT,
              "theme index out of range, check config.h / themes.h");

namespace anim {
namespace {

U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C u8g2(OLED_FLIP ? U8G2_R2 : U8G2_R0,
                                            U8X8_PIN_NONE, PIN_SCL, PIN_SDA);

const Theme& self = THEMES[SELF_THEME_INDEX];
const Theme& peer = THEMES[PEER_THEME_INDEX];

enum State : uint8_t { ST_BOOT, ST_IDLE, ST_BLANK, ST_FAR, ST_NEAR, ST_CLOSE };
State state = ST_BOOT;
uint32_t stateSinceMs = 0;
uint32_t lastCloseMs = 0;     // last frame drawn in CLOSE
bool everClose = false;
uint32_t greetUntilMs = 0;
uint32_t nextFrameMs = 0;
uint8_t contrast = 0;
bool panelOn = true;

void setContrast(uint8_t c) {
  if (c == contrast) return;
  contrast = c;
  u8g2.setContrast(c);
}

void setPanel(bool on) {
  if (on == panelOn) return;
  panelOn = on;
  u8g2.setPowerSave(on ? 0 : 1);
}

// 0..1 triangle-ish smooth wave, period in ms
float wave(uint32_t clk, uint32_t period) {
  return 0.5f - 0.5f * cosf((clk % period) * (TWO_PI / period));
}

void drawSprite(const Anim& a, int x, int y, uint32_t clk, bool mirror = false) {
  uint8_t f = (clk / a.frameMs) % a.frameCount;
  const uint8_t* bits = a.frames[f];
  if (!mirror) {
    u8g2.drawXBMP(x, y, a.w, a.h, bits);
    return;
  }
  // U8g2 has no flipped XBM draw, so mirror pixel by pixel (XBM rows are LSB-first).
  const uint8_t bytesPerRow = (a.w + 7) / 8;
  for (uint8_t row = 0; row < a.h; row++) {
    for (uint8_t col = 0; col < a.w; col++) {
      if (pgm_read_byte(bits + row * bytesPerRow + col / 8) & (1 << (col & 7))) {
        u8g2.drawPixel(x + a.w - 1 - col, y + row);
      }
    }
  }
}

// Signal bars in the top-right corner, n = 0..3
void drawBars(uint8_t n) {
  for (uint8_t i = 0; i < 3; i++) {
    int h = 3 + i * 3;
    int x = 116 + i * 4;
    if (i < n) u8g2.drawBox(x, 10 - h, 3, h);
    else u8g2.drawFrame(x, 10 - h, 3, h);
  }
}

void drawBoot() {
  const Anim& a = self.sit;
  drawSprite(a, 2, (32 - a.h) / 2, millis());
  const int x = a.w + 10;
#ifdef BOOT_NAME
  // Custom name from local.h, vertically centered. ~14 characters fit.
  u8g2.setFont(u8g2_font_7x14B_tf);
  u8g2.drawStr(x, 21, BOOT_NAME);
#else
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(x, 14, self.name);
  char buf[12];
  snprintf(buf, sizeof(buf), "ID %d", DEVICE_ID);
  u8g2.drawStr(x, 27, buf);
#endif
}

void drawSitCentered(uint32_t clk) {
  const Anim& a = self.sit;
  drawSprite(a, (128 - a.w) / 2, 32 - a.h, clk);
}

void drawIdle(uint32_t clk) { drawSitCentered(clk); }

// FAR: sitting, with blink / ear / tail animation.
void drawFar(uint32_t clk) {
  drawSitCentered(clk);
  drawBars(1);
}

// NEAR: walks left to right, turns around, walks back.
void drawNear(uint32_t clk) {
  const Anim& a = self.walk;
  const uint32_t travel = 128 - a.w;
  const uint32_t legMs = travel * 1000 / NEAR_WALK_PX_PER_S;   // one crossing
  uint32_t t = clk % (2 * legMs);
  bool goingRight = t < legMs;
  uint32_t into = goingRight ? t : t - legMs;
  int x = (int)(into * travel / legMs);
  if (!goingRight) x = (int)travel - x;
  drawSprite(a, x, 32 - a.h, clk, !goingRight);   // art faces right, mirror on the way back
  drawBars(2);
}

// CLOSE: both sitting side by side, bouncing, sparkles around them.
void drawClose(uint32_t now, uint32_t clk) {
  lastCloseMs = now;
  drawBars(3);
  // Greeting: on arrival (see enter()), optionally repeated. Timed off local
  // millis(), not the synced clock, so a sync change can't trigger it.
  bool greet = (int32_t)(greetUntilMs - now) > 0;
#if CLOSE_MSG_REPEAT_MS > 0
  greet = greet || ((now - stateSinceMs) % CLOSE_MSG_REPEAT_MS) < CLOSE_MSG_MS;
#endif
  if (greet) {
#ifdef CLOSE_MESSAGE
    const char* msg = CLOSE_MESSAGE;   // private text from local.h
#else
    const char* msg = self.closeMessage;
#endif
    u8g2.setFont(u8g2_font_6x10_tf);
    int w = u8g2.getStrWidth(msg);
    u8g2.drawStr((128 - w) / 2, 20, msg);
    return;
  }

  const Anim& a = self.sit;
  const Anim& b = peer.sit;
  float s = wave(clk, 1600);                              // gentle lean toward each other
  int bobA = (int)(wave(clk, 500) * (32 - a.h));          // bounce
  int bobB = (int)(wave(clk + 250, 500) * (32 - b.h));
  int ax = 64 - CLOSE_GAP_PX / 2 - a.w + (int)(s * 3);
  int bx = 64 + CLOSE_GAP_PX / 2 - (int)(s * 3);
  // Left one looks right, right one is mirrored to look left. Offset the peer's
  // clock so the two don't blink at the same moment.
  drawSprite(a, ax, (32 - a.h) - bobA, clk);
  drawSprite(b, bx, (32 - b.h) - bobB, clk + 1300, true);

  // Sparkles drifting up across the screen. Deterministic from clk so synced units match.
  for (uint8_t i = 0; i < 7; i++) {
    int x = (i * 41 + 9) % 128;
    int y = 31 - (int)((clk / 30 + i * 13) % 34);
    x += (int)(2.0f * sinf((clk + i * 300) * 0.006f));
    if ((i + clk / 200) % 3 == 0) {
      u8g2.drawPixel(x, y);
      u8g2.drawPixel(x - 1, y);
      u8g2.drawPixel(x + 1, y);
      u8g2.drawPixel(x, y - 1);
      u8g2.drawPixel(x, y + 1);
    } else {
      u8g2.drawPixel(x, y);
    }
  }
}

State stateFor(Zone z) {
  switch (z) {
    case ZONE_FAR: return ST_FAR;
    case ZONE_NEAR: return ST_NEAR;
    case ZONE_CLOSE: return ST_CLOSE;
    default: return ST_IDLE;
  }
}

void enter(State s, uint32_t now) {
  if (s == ST_CLOSE && (!everClose || now - lastCloseMs >= CLOSE_MSG_COOLDOWN_MS)) {
    greetUntilMs = now + CLOSE_MSG_MS;   // a real arrival, not a brief dropout
  }
  if (s == ST_CLOSE) everClose = true;
  state = s;
  stateSinceMs = now;
  nextFrameMs = now;  // redraw immediately on change
  switch (s) {
    case ST_BLANK: setPanel(false); break;
    case ST_IDLE: setPanel(true); setContrast(OLED_CONTRAST_MIN); break;
    case ST_FAR: setPanel(true); setContrast(OLED_CONTRAST_MAX / 2); break;
    case ST_NEAR: setPanel(true); setContrast(OLED_CONTRAST_MAX); break;
    default: setPanel(true); setContrast(OLED_CONTRAST_MAX); break;
  }
}

}  // namespace

void begin(bool splash) {
#if DEBUG_I2C_SCAN
  Wire.begin(PIN_SDA, PIN_SCL);
  Serial.print("# I2C devices:");
  uint8_t found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { Serial.printf(" 0x%02X", a); found++; }
  }
  Serial.println(found ? "" : " none (check SDA/SCL wiring)");
#endif
  u8g2.setI2CAddress(OLED_I2C_ADDR << 1);  // U8g2 takes the 8-bit form
  u8g2.setBusClock(OLED_I2C_HZ);
  u8g2.begin();
  contrast = 0;
  setContrast(OLED_CONTRAST_MAX);
  enter(splash ? ST_BOOT : ST_IDLE, millis());
}

void sleep() {
  // The XIAO keeps 3V3 up in deep sleep, so the panel holds this state while asleep.
  u8g2.setPowerSave(1);
  panelOn = false;
}

void update(uint32_t now, uint32_t clk, Zone zone) {
  // State transitions
  if (state == ST_BOOT) {
    if (now - stateSinceMs >= BOOT_SPLASH_MS) enter(stateFor(zone), now);
  } else {
    State want = stateFor(zone);
    bool idleFamily = (state == ST_IDLE || state == ST_BLANK);
    if (want == ST_IDLE) {
      if (!idleFamily) enter(ST_IDLE, now);
      else if (state == ST_IDLE && now - stateSinceMs >= OLED_IDLE_BLANK_MS) enter(ST_BLANK, now);
    } else if (want != state) {
      enter(want, now);
    }
  }

  if (state == ST_BLANK) return;  // panel off, no I2C traffic
  if ((int32_t)(now - nextFrameMs) < 0) return;
  nextFrameMs = now + ANIM_FRAME_MS;

  u8g2.clearBuffer();
  switch (state) {
    case ST_BOOT: drawBoot(); break;
    case ST_IDLE: drawIdle(clk); break;
    case ST_FAR: drawFar(clk); break;
    case ST_NEAR: drawNear(clk); break;
    case ST_CLOSE: drawClose(now, clk); break;
    default: break;
  }
  u8g2.sendBuffer();
}

}  // namespace anim
