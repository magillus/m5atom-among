#pragma once

#if defined(TARGET_M5ATOMS3R)

#include <M5Unified.h>
#include "among_art.h"
#if defined(ENABLE_ECHO_BASE)
#include "among_audio.h"
#endif

namespace RendererS3R {

using namespace AmongArt;

static M5Canvas canvas(&M5.Display);
static constexpr int16_t SCREEN_W = 128;
static constexpr int16_t SCREEN_H = 128;
static constexpr int16_t SCALE    = 6;  // 16x16 sprite -> 96x96 px

inline uint16_t to565(const Rgb& c) {
  return M5.Display.color565(c.r, c.g, c.b);
}

inline Rgb lerpRgb(const Rgb& a, const Rgb& b, uint8_t t, uint8_t maxT) {
  return {
    static_cast<uint8_t>(a.r + ((static_cast<int>(b.r) - a.r) * t) / maxT),
    static_cast<uint8_t>(a.g + ((static_cast<int>(b.g) - a.g) * t) / maxT),
    static_cast<uint8_t>(a.b + ((static_cast<int>(b.b) - a.b) * t) / maxT)
  };
}

inline uint32_t hash32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return x;
}

inline void init() {
  auto cfg = M5.config();
#if defined(ENABLE_ECHO_BASE)
  AmongAudio::configureM5Config(cfg);
#endif
  M5.begin(cfg);
  M5.Display.setBrightness(200);
  M5.Display.setRotation(0);
  canvas.setColorDepth(16);
  canvas.createSprite(SCREEN_W, SCREEN_H);
#if defined(ENABLE_ECHO_BASE)
  AmongAudio::init();
#endif
}

inline void drawBackdrop(uint8_t picIdx, uint8_t bgIdx, const BgTheme& bg, uint8_t animPhase) {
  // Smooth vertical gradient
  for (int16_t y = 0; y < SCREEN_H; ++y) {
    Rgb rowColor = lerpRgb(bg.topColor, bg.bottomColor, static_cast<uint8_t>(y), SCREEN_H - 1);
    canvas.drawFastHLine(0, y, SCREEN_W, to565(rowColor));
  }

  // Subtle decorative deck floor line on indoor themes (Skeld Deck / Medbay)
  if (bgIdx == 2 || bgIdx == 4) {
    canvas.drawFastHLine(0, 108, SCREEN_W, to565(bg.accentColor));
  }

  // Deterministic starfield / dust specks unique to each picture
  constexpr int STAR_COUNT = 22;
  for (int i = 0; i < STAR_COUNT; ++i) {
    uint32_t h = hash32(static_cast<uint32_t>(picIdx) * 97u + static_cast<uint32_t>(i) * 31u + 7u);
    int16_t sx = h % SCREEN_W;
    int16_t sy = (h >> 8) % 110;
    uint8_t size = ((h >> 16) % 5 == 0) ? 2 : 1;
    bool twinkle = ((h >> 20) + animPhase) % 4 == 0;
    Rgb sc = twinkle ? bg.accentColor : bg.starColor;
    if (size == 2) {
      canvas.fillRect(sx, sy, 2, 2, to565(sc));
    } else {
      canvas.drawPixel(sx, sy, to565(sc));
    }
  }
}

inline bool lookupSpriteColor(char ch,
                              const ColorTheme& col,
                              const PostureDef& pos,
                              uint8_t visorStyle,
                              Rgb& out) {
  switch (ch) {
    case '.': return false;
    case '#': out = {12, 14, 22}; return true;
    case 'B': out = col.mainRgb; return true;
    case 'S': out = col.shadowRgb; return true;
    case 'H': out = col.hiRgb; return true;
    case 'V': out = visorMainColor(visorStyle); return true;
    case 'W': out = {250, 252, 255}; return true;
    case 'D': out = visorDarkColor(visorStyle); return true;
    case 'A': out = pos.accent1; return true;
    case 'C': out = pos.accent2; return true;
    case 'O': out = {242, 246, 252}; return true;
    default:  return false;
  }
}

inline void drawPicture(uint8_t picIdx, bool isImpostor = false, uint8_t animPhase = 0) {
  const AmongPicture& pic = PICTURES[picIdx];
  const ColorTheme& col   = COLORS[pic.colorIdx];
  const uint8_t postureId = isImpostor ? POSTURE_IMPOSTOR : pic.postureIdx;
  const uint8_t visorId   = isImpostor ? VISOR_RED : pic.visorStyle;
  const uint8_t bgId      = isImpostor ? 3 : pic.bgIdx;  // Reactor red backdrop for Impostor
  const PostureDef& pos   = POSTURES[postureId];
  const HatDef& hat       = HATS[pic.hatIdx];
  const BgTheme& bg       = BG_THEMES[bgId];

  drawBackdrop(picIdx, bgId, bg, animPhase);

  // Subtle floating bob for zero-G / ghost / jumping / ejected postures
  int16_t bobY = 0;
  if (postureId == 5 || postureId == 9 || postureId == 13 || postureId == 14) {
    bobY = (animPhase & 1) ? -2 : 2;
  }

  const int16_t originX = (SCREEN_W - 16 * SCALE) / 2;  // 16
  const int16_t originY = (isImpostor ? 15 : 12) + bobY;

  // Ground shadow for non-floating postures
  if (postureId != 5 && postureId != 9 && postureId != 10 &&
      postureId != 13 && postureId != 14) {
    canvas.fillEllipse(SCREEN_W / 2, originY + 16 * SCALE - 1, 28, 4, M5.Display.color565(6, 8, 16));
  }

  // Draw 16x16 Among Us crewmate sprite
  for (int y = 0; y < 16; ++y) {
    const char* row = pos.sprite16[y];
    for (int x = 0; x < 16; ++x) {
      Rgb px;
      if (lookupSpriteColor(row[x], col, pos, visorId, px)) {
        canvas.fillRect(originX + x * SCALE, originY + y * SCALE, SCALE, SCALE, to565(px));
      }
    }
  }

  // Draw hat overlay if enabled for this posture
  if (pos.allowHat && pic.hatIdx > 0) {
    for (int hy = 0; hy < 4; ++hy) {
      const char* hrow = hat.rows[hy];
      for (int hx = 0; hx < 8; ++hx) {
        char hc = hrow[hx];
        if (hc == '.') continue;
        Rgb px = {12, 14, 22};
        if (hc == '1') px = hat.primary;
        else if (hc == '2') px = hat.secondary;
        int16_t pxX = originX + (pos.hatOffsetX + hx) * SCALE;
        int16_t pxY = originY + (pos.hatOffsetY + hy) * SCALE;
        canvas.fillRect(pxX, pxY, SCALE, SCALE, to565(px));
      }
    }
  }

  if (isImpostor) {
    // Pulsing crimson alert border + top IMPOSTOR! banner
    uint16_t alertCol = (animPhase & 1) ? M5.Display.color565(255, 35, 45)
                                        : M5.Display.color565(170, 15, 25);
    canvas.drawRect(0, 0, SCREEN_W, SCREEN_H, alertCol);
    canvas.drawRect(1, 1, SCREEN_W - 2, SCREEN_H - 2, alertCol);

    canvas.fillRect(2, 2, SCREEN_W - 4, 13, M5.Display.color565(120, 8, 18));
    canvas.setTextSize(1);
    canvas.setTextDatum(middle_center);
    canvas.setTextColor((animPhase & 1) ? TFT_WHITE : M5.Display.color565(255, 210, 90));
    canvas.drawString("!! IMPOSTOR !!", SCREEN_W / 2, 9);
  }

  // Bottom HUD bar showing picture number, color, and posture
  uint16_t hudBg = isImpostor ? M5.Display.color565(55, 6, 12) : M5.Display.color565(10, 12, 22);
  uint16_t hudLine = isImpostor ? M5.Display.color565(255, 40, 50) : to565(col.mainRgb);
  canvas.fillRect(0, 113, SCREEN_W, 15, hudBg);
  canvas.drawFastHLine(0, 113, SCREEN_W, hudLine);

#if defined(ENABLE_ECHO_BASE)
  // Tiny speaker/audio-active icon at top-right when Echo Base is connected
  if (!isImpostor && AmongAudio::isEchoDetected()) {
    uint16_t spkCol = M5.Speaker.isPlaying(0)
                          ? M5.Display.color565(90, 255, 160)
                          : M5.Display.color565(100, 120, 155);
    canvas.fillRect(116, 5, 3, 5, spkCol);
    canvas.fillTriangle(119, 5, 119, 9, 122, 3, spkCol);
    canvas.fillTriangle(119, 9, 122, 11, 122, 3, spkCol);
    if (M5.Speaker.isPlaying(0)) {
      canvas.drawFastVLine(124, 5, 5, spkCol);
      canvas.drawFastVLine(126, 4, 7, spkCol);
    }
  }
#endif

  canvas.setTextSize(1);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(isImpostor ? M5.Display.color565(255, 110, 110) : to565(col.hiRgb));
  char numBuf[8];
  snprintf(numBuf, sizeof(numBuf), "#%03u", static_cast<unsigned>(picIdx + 1));
  canvas.drawString(numBuf, 3, 121);

  canvas.setTextDatum(middle_right);
  canvas.setTextColor(TFT_WHITE);
  char labelBuf[28];
  if (isImpostor) {
    snprintf(labelBuf, sizeof(labelBuf), "%s IMPOSTOR", col.name);
  } else {
    snprintf(labelBuf, sizeof(labelBuf), "%s %s", col.name, pos.name);
  }
  canvas.drawString(labelBuf, SCREEN_W - 3, 121);

  canvas.pushSprite(0, 0);
}

inline void playShuffleFlash(const ColorTheme& col) {
  canvas.fillScreen(to565(col.shadowRgb));
  canvas.fillCircle(SCREEN_W / 2, SCREEN_H / 2, 26, to565(col.mainRgb));
  canvas.pushSprite(0, 0);
  delay(45);
}

inline void playImpostorAlert() {
  for (int i = 0; i < 2; ++i) {
    canvas.fillScreen(M5.Display.color565(210, 15, 25));
    canvas.setTextSize(2);
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("IMPOSTOR", SCREEN_W / 2, SCREEN_H / 2);
    canvas.pushSprite(0, 0);
    delay(90);

    canvas.fillScreen(M5.Display.color565(25, 4, 8));
    canvas.pushSprite(0, 0);
    delay(55);
  }
}

inline bool wasButtonPressed() {
  M5.update();
  return M5.BtnA.wasPressed();
}

}  // namespace RendererS3R

#endif  // TARGET_M5ATOMS3R
