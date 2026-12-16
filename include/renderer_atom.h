#pragma once

#if defined(TARGET_M5ATOM_LITE)

#include <Adafruit_NeoPixel.h>
#include "among_art.h"

namespace RendererAtom {

using namespace AmongArt;

static constexpr uint8_t LED_PIN        = 27;
static constexpr uint8_t BTN_PIN        = 39;
static constexpr uint8_t LED_COUNT      = 25;   // 5x5 M5Atom Matrix (LED 0 also drives 1-LED Lite)
static constexpr uint8_t LED_BRIGHTNESS = 28;   // Safe & vivid for M5Atom enclosure (max ~40 recommended)

static Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// Debounced active-LOW button state (GPIO39 has external 10k pull-up on M5Atom)
static bool lastRawPressed   = false;
static bool stablePressed    = false;
static uint32_t lastEdgeMs   = 0;

inline uint32_t toNeoColor(const Rgb& c) {
  return strip.Color(c.r, c.g, c.b);
}

inline uint8_t xyToIndex(uint8_t x, uint8_t y) {
  // M5Atom Matrix 5x5 is row-major (0..4 top row, ..., 20..24 bottom row)
  return static_cast<uint8_t>(y * 5 + x);
}

inline void init() {
  pinMode(BTN_PIN, INPUT);
  strip.begin();
  strip.setBrightness(LED_BRIGHTNESS);
  strip.clear();
  strip.show();
}

inline void drawPicture(uint8_t picIdx, bool isImpostor = false, uint8_t animPhase = 0) {
  const AmongPicture& pic = PICTURES[picIdx];
  const ColorTheme& col   = COLORS[pic.colorIdx];
  const uint8_t postureId = isImpostor ? POSTURE_IMPOSTOR : pic.postureIdx;
  const uint8_t visorId   = isImpostor ? VISOR_RED : pic.visorStyle;
  const PostureDef& pos   = POSTURES[postureId];
  const HatDef& hat       = HATS[pic.hatIdx];

  strip.clear();

#if defined(ATOM_SINGLE_LED) && ATOM_SINGLE_LED
  // Single-LED fallback for 1-LED M5Atom Lite
  if (isImpostor) {
    Rgb alarm = (animPhase & 1) ? Rgb{255, 10, 10} : col.ledMain;
    strip.setPixelColor(0, toNeoColor(alarm));
  } else {
    Rgb c = (animPhase & 1) ? col.ledMain : col.mainRgb;
    strip.setPixelColor(0, toNeoColor(c));
  }
  strip.show();
  return;
#endif

  Rgb visor = visorLedColor(visorId);
  // Gentle subtle shimmer on visor specular pixel
  if (animPhase & 1) {
    visor = {
      static_cast<uint8_t>(min<int>(255, visor.r + 25)),
      static_cast<uint8_t>(min<int>(255, visor.g + 20)),
      static_cast<uint8_t>(min<int>(255, visor.b + 15))
    };
  }

  for (uint8_t y = 0; y < 5; ++y) {
    const char* row = pos.sprite5[y];
    for (uint8_t x = 0; x < 5; ++x) {
      char ch = row[x];
      Rgb px = {0, 0, 0};
      bool lit = true;
      switch (ch) {
        case '.': lit = false; break;
        case 'B': px = col.ledMain; break;
        case 'S': px = col.ledShadow; break;
        case 'H': px = col.hiRgb; break;
        case 'V': px = visor; break;
        case 'W': px = {255, 255, 255}; break;
        case 'A': px = pos.accent1; break;
        case 'C': px = pos.accent2; break;
        case 'O': px = {245, 245, 255}; break;
        default:  lit = false; break;
      }
      if (lit) {
        strip.setPixelColor(xyToIndex(x, y), toNeoColor(px));
      }
    }
  }

  // Show a distinct hat jewel pixel on the crown of the 5x5 head when wearing a hat
  if (pos.allowHat && pic.hatIdx > 0 && pos.sprite5[0][2] == 'B') {
    strip.setPixelColor(xyToIndex(2, 0), toNeoColor(hat.primary));
  }

  // Pulsing red alarm corners when Impostor is active!
  if (isImpostor) {
    uint32_t alarmCol = (animPhase & 1) ? strip.Color(255, 10, 15) : strip.Color(90, 0, 5);
    strip.setPixelColor(xyToIndex(4, 0), alarmCol);
    strip.setPixelColor(xyToIndex(4, 4), alarmCol);
  }

  strip.show();
}

inline void playShuffleFlash(const ColorTheme& col) {
#if defined(ATOM_SINGLE_LED) && ATOM_SINGLE_LED
  strip.setPixelColor(0, strip.Color(140, 235, 255));
  strip.show();
  delay(45);
  return;
#endif

  // Quick snappy horizontal wipe across the 5x5 LED matrix
  for (uint8_t x = 0; x < 5; ++x) {
    strip.clear();
    for (uint8_t y = 0; y < 5; ++y) {
      strip.setPixelColor(xyToIndex(x, y), toNeoColor(col.ledMain));
    }
    strip.show();
    delay(14);
  }
}

inline void playImpostorAlert() {
  for (int i = 0; i < 2; ++i) {
    for (uint8_t idx = 0; idx < LED_COUNT; ++idx) {
      strip.setPixelColor(idx, strip.Color(255, 10, 15));
    }
    strip.show();
    delay(80);
    strip.clear();
    strip.show();
    delay(55);
  }
}

inline bool wasButtonPressed() {
  bool rawPressed = (digitalRead(BTN_PIN) == LOW);
  uint32_t now = millis();
  if (rawPressed != lastRawPressed) {
    lastRawPressed = rawPressed;
    lastEdgeMs = now;
  }
  if ((now - lastEdgeMs) >= 35) {
    if (rawPressed != stablePressed) {
      stablePressed = rawPressed;
      if (stablePressed) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace RendererAtom

#endif  // TARGET_M5ATOM_LITE
