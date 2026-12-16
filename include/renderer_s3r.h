#pragma once

#if defined(TARGET_M5ATOMS3R)

#include <M5Unified.h>
#include "among_art.h"
#include "ble_party.h"
#include "game_hockey.h"
#include "game_maze.h"
#include "game_rlgl.h"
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

// Distinct player badge colors for P1..P4
inline Rgb playerColor(uint8_t pid) {
  switch (pid % 4) {
    case 0: return { 56, 235, 255};  // P1 Cyan
    case 1: return {255,  85, 195};  // P2 Pink
    case 2: return {255, 225,  60};  // P3 Yellow
    default: return { 90, 255,  95}; // P4 Lime
  }
}

inline void drawHoldOverlay(float pairProgress, bool inGame, uint32_t holdMs) {
  if (pairProgress <= 0.01f) return;
  int16_t barW = static_cast<int16_t>((SCREEN_W - 12) * pairProgress);
  canvas.fillRoundRect(4, SCREEN_H - 22, SCREEN_W - 8, 18, 4, M5.Display.color565(8, 12, 24));
  canvas.drawRoundRect(4, SCREEN_H - 22, SCREEN_W - 8, 18, 4, M5.Display.color565(80, 220, 255));
  uint16_t fillCol = (pairProgress > 0.78f) ? M5.Display.color565(80, 255, 140)
                                            : M5.Display.color565(40, 190, 255);
  if (barW > 2) {
    canvas.fillRoundRect(6, SCREEN_H - 20, barW, 14, 3, fillCol);
  }
  canvas.setTextSize(1);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(TFT_WHITE);
  if (inGame && holdMs >= 1400 && holdMs < 3600) {
    canvas.drawString("REL:MENU / HOLD:PAIR", SCREEN_W / 2, SCREEN_H - 13);
  } else {
    canvas.drawString("HOLD 4s: BLE PAIR", SCREEN_W / 2, SCREEN_H - 13);
  }
}

inline void drawMenu(uint8_t selectedGame,
                     uint8_t playerCount,
                     uint8_t myId,
                     bool isHost,
                     uint8_t animPhase,
                     float pairProgress) {
  // Deep space menu gradient
  for (int16_t y = 0; y < SCREEN_H; ++y) {
    Rgb c = lerpRgb({10, 14, 34}, {20, 14, 46}, static_cast<uint8_t>(y), SCREEN_H - 1);
    canvas.drawFastHLine(0, y, SCREEN_W, to565(c));
  }

  // Top status bar: player count + role + Echo Base speaker icon
  canvas.fillRect(0, 0, SCREEN_W, 16, M5.Display.color565(12, 16, 30));
  canvas.drawFastHLine(0, 16, SCREEN_W, M5.Display.color565(50, 90, 160));
  canvas.setTextSize(1);
  canvas.setTextDatum(middle_left);
  if (playerCount > 1) {
    canvas.setTextColor(to565(playerColor(myId)));
    char pbuf[24];
    snprintf(pbuf, sizeof(pbuf), "%uP %sP%u",
             static_cast<unsigned>(playerCount),
             isHost ? "HOST " : "",
             static_cast<unsigned>(myId + 1));
    canvas.drawString(pbuf, 4, 8);
  } else {
    canvas.setTextColor(M5.Display.color565(160, 185, 220));
    canvas.drawString("SOLO MODE", 4, 8);
  }

#if defined(ENABLE_ECHO_BASE)
  if (AmongAudio::isEchoDetected()) {
    uint16_t sc = M5.Display.color565(90, 255, 160);
    canvas.fillRect(114, 5, 3, 5, sc);
    canvas.fillTriangle(117, 5, 117, 9, 120, 3, sc);
    canvas.fillTriangle(117, 9, 120, 11, 120, 3, sc);
  }
#endif

  // Center game preview card
  uint16_t accent = M5.Display.color565(235, 55, 65);
  if (selectedGame == 1)      accent = M5.Display.color565(50, 225, 255);
  else if (selectedGame == 2) accent = M5.Display.color565(90, 255, 130);
  else if (selectedGame == 3) accent = M5.Display.color565(255, 215, 50);

  canvas.fillRoundRect(14, 22, 100, 74, 8, M5.Display.color565(14, 18, 36));
  canvas.drawRoundRect(14, 22, 100, 74, 8, accent);

  // Tilt chevrons
  if (isHost) {
    uint16_t arrCol = (animPhase & 1) ? TFT_WHITE : accent;
    canvas.fillTriangle(3, 59, 10, 52, 10, 66, arrCol);
    canvas.fillTriangle(124, 59, 117, 52, 117, 66, arrCol);
  }

  if (selectedGame == 0) {
    // Game 0: Among Us preview
    const ColorTheme& col = COLORS[(animPhase / 2) % 6];
    const PostureDef& pos = POSTURES[0];
    int16_t ox = 40;
    int16_t oy = 25;
    for (int y = 0; y < 16; ++y) {
      for (int x = 0; x < 16; ++x) {
        Rgb px;
        if (lookupSpriteColor(pos.sprite16[y][x], col, pos, VISOR_CLASSIC, px)) {
          canvas.fillRect(ox + x * 3, oy + y * 3, 3, 3, to565(px));
        }
      }
    }
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("AMONG US", 64, 80);
    canvas.setTextColor(M5.Display.color565(255, 150, 150));
    canvas.drawString("100 PICS + SUS", 64, 90);
  } else if (selectedGame == 1) {
    // Game 1: Neon Air Hockey preview
    canvas.drawRoundRect(28, 28, 72, 42, 4, M5.Display.color565(40, 120, 180));
    canvas.drawFastHLine(30, 49, 68, M5.Display.color565(30, 65, 110));
    int16_t px = 46 + static_cast<int16_t>(sinf(animPhase * 0.45f) * 18.0f);
    int16_t bx = 64 + static_cast<int16_t>(cosf(animPhase * 0.65f) * 24.0f);
    int16_t by = 49 + static_cast<int16_t>(sinf(animPhase * 0.85f) * 13.0f);
    canvas.fillRoundRect(px, 64, 24, 4, 2, M5.Display.color565(60, 240, 255));
    canvas.fillRoundRect(92 - (px - 28), 31, 24, 4, 2, M5.Display.color565(255, 80, 160));
    canvas.fillCircle(bx, by, 4, M5.Display.color565(255, 220, 60));

    canvas.setTextDatum(middle_center);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("AIR HOCKEY", 64, 80);
    canvas.setTextColor(M5.Display.color565(110, 235, 255));
    canvas.drawString("TILT + SMASH", 64, 90);
  } else if (selectedGame == 2) {
    // Game 2: Tilt Maze Runner preview
    canvas.drawRect(36, 27, 56, 44, M5.Display.color565(70, 150, 120));
    canvas.fillRect(48, 27, 4, 28, M5.Display.color565(60, 130, 105));
    canvas.fillRect(62, 42, 4, 29, M5.Display.color565(60, 130, 105));
    canvas.fillRect(76, 27, 4, 24, M5.Display.color565(60, 130, 105));
    canvas.fillCircle(42, 34 + (animPhase % 3) * 8, 4, M5.Display.color565(60, 240, 255));
    canvas.fillRect(83, 60, 6, 6, M5.Display.color565(80, 255, 110));

    canvas.setTextDatum(middle_center);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("MAZE RUNNER", 64, 80);
    canvas.setTextColor(M5.Display.color565(120, 255, 160));
    canvas.drawString("TILT + DASH", 64, 90);
  } else {
    // Game 3: Red Light / Green Light preview
    bool isRed = ((animPhase / 3) & 1) != 0;
    canvas.fillRoundRect(50, 26, 28, 45, 6, M5.Display.color565(28, 32, 44));
    canvas.drawRoundRect(50, 26, 28, 45, 6, M5.Display.color565(90, 100, 125));
    canvas.fillCircle(64, 38, 7, isRed ? M5.Display.color565(255, 45, 55) : M5.Display.color565(60, 18, 22));
    canvas.fillCircle(64, 59, 7, isRed ? M5.Display.color565(18, 55, 25) : M5.Display.color565(55, 255, 110));

    canvas.setTextDatum(middle_center);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("RED / GREEN", 64, 80);
    canvas.setTextColor(M5.Display.color565(255, 230, 110));
    canvas.drawString("SHAKE & FREEZE", 64, 90);
  }

  // 4 Page dots
  for (uint8_t i = 0; i < 4; ++i) {
    uint16_t dc = (i == selectedGame) ? accent : M5.Display.color565(60, 70, 95);
    canvas.fillCircle(43 + i * 14, 103, i == selectedGame ? 3 : 2, dc);
  }

  // Footer instructions
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(M5.Display.color565(170, 195, 225));
  if (isHost) {
    canvas.drawString("TILT:PICK  CLICK:GO", 64, 114);
    canvas.setTextColor(M5.Display.color565(105, 165, 210));
    canvas.drawString("HOLD 4s: PAIR (1-4P)", 64, 123);
  } else {
    canvas.drawString("HOST PICKS GAME...", 64, 118);
  }

  drawHoldOverlay(pairProgress, false, 0);
  canvas.pushSprite(0, 0);
}

inline void drawPairing(BleParty::PairPhase phase,
                        uint8_t discovered,
                        uint8_t myId,
                        uint8_t animPhase) {
  canvas.fillScreen(M5.Display.color565(8, 12, 26));

  // Expanding BLE radar rings
  uint16_t ringCol = (phase == BleParty::PAIR_DONE_SYNC)
                         ? M5.Display.color565(60, 255, 130)
                         : (phase == BleParty::PAIR_DONE_SOLO
                                ? M5.Display.color565(255, 180, 60)
                                : M5.Display.color565(40, 200, 255));
  int16_t r1 = 14 + (animPhase * 4) % 36;
  int16_t r2 = 14 + ((animPhase * 4 + 18) % 36);
  canvas.drawCircle(64, 54, r1, ringCol);
  canvas.drawCircle(64, 54, r2, M5.Display.color565(25, 70, 120));
  canvas.fillCircle(64, 54, 10, ringCol);

  canvas.setTextSize(1);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(TFT_BLACK);
  canvas.drawString("BLE", 64, 54);

  // Title
  canvas.setTextColor(TFT_WHITE);
  if (phase == BleParty::PAIR_DISCOVER) {
    canvas.drawString("FINDING PLAYERS...", 64, 12);
  } else if (phase == BleParty::PAIR_CONNECTING) {
    canvas.drawString("SYNCING PARTY...", 64, 12);
  } else if (phase == BleParty::PAIR_DONE_SYNC) {
    canvas.setTextColor(M5.Display.color565(90, 255, 150));
    char sbuf[24];
    snprintf(sbuf, sizeof(sbuf), "SYNCED! %u PLAYERS", static_cast<unsigned>(discovered));
    canvas.drawString(sbuf, 64, 12);
  } else {
    canvas.setTextColor(M5.Display.color565(255, 200, 80));
    canvas.drawString("SOLO MODE (1P)", 64, 12);
  }

  // 4 Player indicator badges
  for (uint8_t i = 0; i < 4; ++i) {
    int16_t cx = 22 + i * 28;
    int16_t cy = 104;
    bool active = (i < discovered);
    uint16_t pc = active ? to565(playerColor(i)) : M5.Display.color565(35, 42, 60);
    canvas.fillCircle(cx, cy, 9, pc);
    if (phase == BleParty::PAIR_DONE_SYNC && i == myId) {
      canvas.drawCircle(cx, cy, 11, TFT_WHITE);
    }
    canvas.setTextColor(active ? TFT_BLACK : M5.Display.color565(90, 100, 125));
    char lb[4];
    snprintf(lb, sizeof(lb), "P%u", static_cast<unsigned>(i + 1));
    canvas.drawString(lb, cx, cy);
  }

  canvas.setTextColor(M5.Display.color565(140, 175, 210));
  canvas.drawString("UP TO 4 DEVICES", 64, 121);
  canvas.pushSprite(0, 0);
}

inline void drawHockey(const GameHockey::State& g, float pairProgress, uint32_t holdMs) {
  const uint32_t now = millis();
  const int16_t topY = 16;
  const int16_t botY = 124;
  const int16_t arenaH = botY - topY;
  const int16_t arenaW = 120;
  const int16_t leftX  = 4;

  // Background flash on miss / score
  uint16_t bgCol = M5.Display.color565(8, 12, 24);
  if (now < g.flashRedUntil)        bgCol = M5.Display.color565(75, 10, 16);
  else if (now < g.flashGreenUntil) bgCol = M5.Display.color565(10, 58, 28);
  canvas.fillScreen(bgCol);

  // Top HUD bar: Player badge, lives hearts, rally counter
  canvas.fillRect(0, 0, SCREEN_W, topY, M5.Display.color565(12, 16, 32));
  canvas.setTextSize(1);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(to565(playerColor(g.myId)));
  char pbuf[10];
  if (g.playerCount == 1) snprintf(pbuf, sizeof(pbuf), "SOLO");
  else                    snprintf(pbuf, sizeof(pbuf), "P%u", static_cast<unsigned>(g.myId + 1));
  canvas.drawString(pbuf, 3, 8);

  // Draw my lives as crisp red dots/hearts
  uint8_t myLives = g.lives[g.myId];
  for (uint8_t i = 0; i < GameHockey::START_LIVES; ++i) {
    uint16_t hc = (i < myLives) ? M5.Display.color565(255, 55, 75) : M5.Display.color565(45, 45, 60);
    canvas.fillCircle(36 + i * 11, 8, 3, hc);
  }

  // Right HUD: Rally count (or AI lives in Solo)
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(M5.Display.color565(255, 225, 100));
  char rbuf[16];
  if (g.playerCount == 1) {
    snprintf(rbuf, sizeof(rbuf), "AI:%u R:%u", static_cast<unsigned>(g.aiLives), static_cast<unsigned>(g.rally));
  } else {
    snprintf(rbuf, sizeof(rbuf), "%uP R:%u", static_cast<unsigned>(g.playerCount), static_cast<unsigned>(g.rally));
  }
  canvas.drawString(rbuf, SCREEN_W - 3, 8);

  // Rink borders & center markings
  uint16_t railCol = M5.Display.color565(40, 125, 200);
  canvas.drawFastVLine(leftX, topY, arenaH, railCol);
  canvas.drawFastVLine(leftX + arenaW, topY, arenaH, railCol);
  for (int x = leftX + 6; x < leftX + arenaW - 4; x += 10) {
    canvas.drawFastHLine(x, topY + arenaH / 2, 5, M5.Display.color565(28, 48, 78));
  }
  canvas.drawCircle(64, topY + arenaH / 2, 16, M5.Display.color565(24, 42, 70));

  // Top edge: AI paddle in Solo, or glowing BLE portal bar in Multiplayer!
  if (g.playerCount == 1) {
    int16_t aiCx = leftX + static_cast<int16_t>(g.aiPaddleX * arenaW);
    canvas.fillRoundRect(aiCx - 19, topY + 2, 38, 5, 2, M5.Display.color565(255, 75, 110));
  } else {
    uint16_t portalCol = g.hasBall ? M5.Display.color565(70, 235, 255)
                                   : to565(playerColor(g.ballOwner));
    canvas.drawFastHLine(leftX + 1, topY, arenaW - 1, portalCol);
    canvas.drawFastHLine(leftX + 1, topY + 1, arenaW - 1, portalCol);
  }

  // Your bottom paddle (glows gold during Smash window!)
  bool smashReady = (now <= g.smashWindowUntil);
  int16_t padW = static_cast<int16_t>(g.paddleHalfW * 2.0f * arenaW);
  int16_t padCx = leftX + static_cast<int16_t>(g.paddleX * arenaW);
  uint16_t padCol = smashReady ? M5.Display.color565(255, 215, 45)
                               : to565(playerColor(g.myId));
  canvas.fillRoundRect(padCx - padW / 2, botY - 8, padW, 6, 3, padCol);
  if (smashReady) {
    canvas.drawRoundRect(padCx - padW / 2 - 2, botY - 10, padW + 4, 10, 4, TFT_WHITE);
  }

  // Draw puck + neon comet trail if on our screen
  if (g.hasBall && !g.matchOver) {
    for (int i = g.trailCount - 1; i >= 0; --i) {
      int16_t tx = leftX + static_cast<int16_t>(g.trail[i].x * arenaW);
      int16_t ty = topY  + static_cast<int16_t>(g.trail[i].y * arenaH);
      uint8_t rad = max<int>(1, 4 - i);
      uint16_t tc = g.isSmash ? M5.Display.color565(220 - i * 35, 70, 20)
                              : M5.Display.color565(40, 170 - i * 28, 230 - i * 35);
      canvas.fillCircle(tx, ty, rad, tc);
    }
    int16_t bx = leftX + static_cast<int16_t>(g.ballX * arenaW);
    int16_t by = topY  + static_cast<int16_t>(g.ballY * arenaH);
    uint16_t ballCol = g.isSmash ? M5.Display.color565(255, 120, 30) : TFT_WHITE;
    canvas.fillCircle(bx, by, 5, ballCol);
    canvas.drawCircle(bx, by, 5, g.isSmash ? M5.Display.color565(255, 240, 80)
                                           : M5.Display.color565(90, 240, 255));

    if (g.waitingServe) {
      canvas.setTextDatum(middle_center);
      canvas.setTextColor(M5.Display.color565(255, 235, 110));
      canvas.drawString("GET READY!", 64, 68);
    }
  } else if (!g.matchOver) {
    // Ball is currently on another player's device!
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(to565(playerColor(g.ballOwner)));
    char obuf[20];
    snprintf(obuf, sizeof(obuf), "PUCK AT P%u", static_cast<unsigned>(g.ballOwner + 1));
    canvas.drawString(obuf, 64, 58);
    canvas.setTextColor(M5.Display.color565(135, 165, 205));
    canvas.drawString("GET READY!", 64, 72);
  }

  // Match Over overlay
  if (g.matchOver) {
    bool iWon = (g.winnerId == g.myId);
    canvas.fillRoundRect(12, 38, 104, 54, 8, M5.Display.color565(10, 14, 28));
    canvas.drawRoundRect(12, 38, 104, 54, 8,
                         iWon ? M5.Display.color565(80, 255, 130)
                              : M5.Display.color565(255, 65, 80));
    canvas.setTextSize(2);
    canvas.setTextDatum(middle_center);
    if (iWon) {
      canvas.setTextColor(M5.Display.color565(90, 255, 145));
      canvas.drawString("YOU WIN!", 64, 56);
    } else if (g.winnerId == 254) {
      canvas.setTextColor(M5.Display.color565(255, 85, 95));
      canvas.drawString("AI WINS!", 64, 56);
    } else {
      canvas.setTextColor(to565(playerColor(g.winnerId)));
      char wbuf[14];
      snprintf(wbuf, sizeof(wbuf), "P%u WINS!", static_cast<unsigned>(g.winnerId + 1));
      canvas.drawString(wbuf, 64, 56);
    }
    canvas.setTextSize(1);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("CLICK: REMATCH", 64, 79);
  }

  drawHoldOverlay(pairProgress, true, holdMs);
  canvas.pushSprite(0, 0);
}

inline void drawPictureWithHold(uint8_t picIdx, bool isImpostor, uint8_t animPhase,
                                float pairProgress, uint32_t holdMs) {
  if (pairProgress <= 0.01f) {
    drawPicture(picIdx, isImpostor, animPhase);
    return;
  }
  drawPicture(picIdx, isImpostor, animPhase);
  drawHoldOverlay(pairProgress, true, holdMs);
  canvas.pushSprite(0, 0);
}

inline void drawMaze(const GameMaze::State& m, uint8_t animPhase,
                     float pairProgress, uint32_t holdMs) {
  const uint32_t now = millis();
  uint16_t bgCol = (now < m.flashRedUntil) ? M5.Display.color565(75, 10, 18)
                                           : M5.Display.color565(8, 12, 22);
  canvas.fillScreen(bgCol);

  // Top HUD strip
  canvas.fillRect(0, 0, SCREEN_W, 15, M5.Display.color565(12, 18, 32));
  canvas.setTextSize(1);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(to565(playerColor(m.myId)));
  char lbuf[14];
  snprintf(lbuf, sizeof(lbuf), "MAZE P%u", static_cast<unsigned>(m.myId + 1));
  canvas.drawString(lbuf, 3, 7);

  canvas.setTextDatum(middle_right);
  bool dashActive = (now < m.dashUntil);
  bool dashReady  = (now >= m.dashReadyAt);
  canvas.setTextColor(dashActive ? M5.Display.color565(255, 225, 60)
                                 : (dashReady ? M5.Display.color565(90, 255, 150)
                                              : M5.Display.color565(120, 130, 150)));
  canvas.drawString(dashActive ? "DASH!" : (dashReady ? "CLK:DASH" : "COOLING"), SCREEN_W - 3, 7);

  // 11x11 Maze rendered at 10x10 px per cell = 110x110 centered at (9, 16)
  constexpr int16_t CELL = 10;
  constexpr int16_t OX   = 9;
  constexpr int16_t OY   = 16;

  uint16_t wallCol = M5.Display.color565(42, 74, 118);
  uint16_t wallHi  = M5.Display.color565(72, 115, 170);

  for (uint8_t y = 0; y < GameMaze::MAZE_H; ++y) {
    for (uint8_t x = 0; x < GameMaze::MAZE_W; ++x) {
      int16_t sx = OX + x * CELL;
      int16_t sy = OY + y * CELL;
      if (m.grid[y][x]) {
        canvas.fillRect(sx, sy, CELL, CELL, wallCol);
        canvas.drawFastHLine(sx, sy, CELL, wallHi);
      }
    }
  }

  // Pulsing Exit Portal at (9, 9)
  int16_t ex = OX + GameMaze::EXIT_X * CELL + CELL / 2;
  int16_t ey = OY + GameMaze::EXIT_Y * CELL + CELL / 2;
  uint16_t exitCol = (animPhase & 1) ? M5.Display.color565(80, 255, 130)
                                     : M5.Display.color565(190, 255, 120);
  canvas.fillCircle(ex, ey, 4, exitCol);
  canvas.drawCircle(ex, ey, 5, TFT_WHITE);

  // Active sabotage slow-trap if dropped by opponent
  if (m.trapActive) {
    int16_t tx = OX + m.trapX * CELL + CELL / 2;
    int16_t ty = OY + m.trapY * CELL + CELL / 2;
    canvas.fillTriangle(tx, ty - 4, tx - 4, ty + 3, tx + 4, ty + 3, M5.Display.color565(255, 70, 50));
  }

  // Draw other players first, then draw myself on top with white ring!
  for (uint8_t i = 0; i < m.playerCount; ++i) {
    if (i == m.myId) continue;
    int16_t px = OX + m.px[i] * CELL + CELL / 2;
    int16_t py = OY + m.py[i] * CELL + CELL / 2;
    canvas.fillCircle(px, py, 3, to565(playerColor(i)));
  }
  {
    int16_t mx = OX + m.px[m.myId] * CELL + CELL / 2;
    int16_t my = OY + m.py[m.myId] * CELL + CELL / 2;
    uint16_t mc = dashActive ? M5.Display.color565(255, 225, 60) : to565(playerColor(m.myId));
    canvas.fillCircle(mx, my, 4, mc);
    canvas.drawCircle(mx, my, 4, TFT_WHITE);
  }

  if (m.matchOver) {
    bool iWon = (m.winnerId == m.myId);
    canvas.fillRoundRect(12, 40, 104, 52, 8, M5.Display.color565(10, 14, 28));
    canvas.drawRoundRect(12, 40, 104, 52, 8,
                         iWon ? M5.Display.color565(80, 255, 130)
                              : M5.Display.color565(255, 80, 90));
    canvas.setTextSize(2);
    canvas.setTextDatum(middle_center);
    if (iWon) {
      canvas.setTextColor(M5.Display.color565(90, 255, 145));
      canvas.drawString("ESCAPED!", 64, 57);
    } else {
      canvas.setTextColor(to565(playerColor(m.winnerId)));
      char wbuf[14];
      snprintf(wbuf, sizeof(wbuf), "P%u WINS!", static_cast<unsigned>(m.winnerId + 1));
      canvas.drawString(wbuf, 64, 57);
    }
    canvas.setTextSize(1);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("CLICK: NEW MAZE", 64, 79);
  }

  drawHoldOverlay(pairProgress, true, holdMs);
  canvas.pushSprite(0, 0);
}

inline void drawRlgl(const GameRlgl::State& r, uint8_t animPhase,
                     float pairProgress, uint32_t holdMs) {
  uint16_t bgCol = M5.Display.color565(10, 38, 20);
  uint16_t lightCol = M5.Display.color565(55, 255, 115);
  const char* lightText = "GREEN: SHAKE!";

  if (r.light == GameRlgl::LIGHT_YELLOW) {
    bgCol = M5.Display.color565(46, 36, 8);
    lightCol = M5.Display.color565(255, 215, 45);
    lightText = "WAIT... STOP!";
  } else if (r.light == GameRlgl::LIGHT_RED) {
    bgCol = (animPhase & 1) ? M5.Display.color565(72, 10, 16) : M5.Display.color565(48, 8, 12);
    lightCol = M5.Display.color565(255, 45, 55);
    lightText = "RED: FREEZE!!";
  }

  canvas.fillScreen(bgCol);

  // Big top traffic-light signal banner
  canvas.fillRoundRect(6, 6, 116, 34, 8, M5.Display.color565(12, 14, 24));
  canvas.drawRoundRect(6, 6, 116, 34, 8, lightCol);
  canvas.fillCircle(20, 23, 8, lightCol);
  canvas.setTextSize(1);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(lightCol);
  canvas.drawString(lightText, 34, 23);

  // Player race progress bars (1..4 players)
  for (uint8_t i = 0; i < r.playerCount; ++i) {
    int16_t y = 48 + i * 16;
    uint16_t pc = r.alive[i] ? to565(playerColor(i)) : M5.Display.color565(120, 30, 35);
    canvas.setTextDatum(middle_left);
    canvas.setTextColor(pc);
    char pb[6];
    snprintf(pb, sizeof(pb), "P%u", static_cast<unsigned>(i + 1));
    canvas.drawString(pb, 5, y + 5);

    canvas.fillRoundRect(24, y, 82, 11, 3, M5.Display.color565(14, 18, 28));
    canvas.drawRoundRect(24, y, 82, 11, 3, i == r.myId ? TFT_WHITE : M5.Display.color565(60, 70, 95));
    int16_t fillW = (r.progress[i] * 78) / 100;
    if (fillW > 0) {
      canvas.fillRoundRect(26, y + 2, fillW, 7, 2, pc);
    }

    canvas.setTextDatum(middle_right);
    canvas.setTextColor(r.alive[i] ? TFT_WHITE : M5.Display.color565(255, 70, 75));
    if (!r.alive[i]) {
      canvas.drawString("OUT", 124, y + 5);
    } else {
      char pct[6];
      snprintf(pct, sizeof(pct), "%u%%", static_cast<unsigned>(r.progress[i]));
      canvas.drawString(pct, 124, y + 5);
    }
  }

  // Live IMU motion meter at bottom when alive
  if (!r.matchOver && r.alive[r.myId]) {
    canvas.setTextDatum(middle_left);
    canvas.setTextColor(M5.Display.color565(180, 200, 225));
    canvas.drawString("MOVE", 6, 118);
    int16_t mw = static_cast<int16_t>(constrain(r.liveMotion * 140.0f, 0.0f, 84.0f));
    canvas.fillRect(36, 114, 84, 8, M5.Display.color565(18, 22, 34));
    uint16_t mc = (r.light == GameRlgl::LIGHT_RED && r.liveMotion > 0.18f)
                      ? M5.Display.color565(255, 50, 55)
                      : lightCol;
    if (mw > 0) canvas.fillRect(36, 114, mw, 8, mc);
  }

  if (r.matchOver) {
    bool iWon = (r.winnerId == r.myId);
    canvas.fillRoundRect(10, 42, 108, 52, 8, M5.Display.color565(10, 14, 28));
    canvas.drawRoundRect(10, 42, 108, 52, 8,
                         iWon ? M5.Display.color565(80, 255, 130)
                              : M5.Display.color565(255, 55, 65));
    canvas.setTextSize(2);
    canvas.setTextDatum(middle_center);
    if (iWon) {
      canvas.setTextColor(M5.Display.color565(90, 255, 145));
      canvas.drawString("SURVIVED!", 64, 59);
    } else if (r.winnerId == 254) {
      canvas.setTextColor(M5.Display.color565(255, 65, 75));
      canvas.drawString("CAUGHT!", 64, 59);
    } else {
      canvas.setTextColor(to565(playerColor(r.winnerId)));
      char wb[14];
      snprintf(wb, sizeof(wb), "P%u WINS!", static_cast<unsigned>(r.winnerId + 1));
      canvas.drawString(wb, 64, 59);
    }
    canvas.setTextSize(1);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("CLICK: PLAY AGAIN", 64, 81);
  }

  drawHoldOverlay(pairProgress, true, holdMs);
  canvas.pushSprite(0, 0);
}

}  // namespace RendererS3R

#endif  // TARGET_M5ATOMS3R
