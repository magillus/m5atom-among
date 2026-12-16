#pragma once

#if defined(TARGET_M5ATOM_LITE)

#include <Adafruit_NeoPixel.h>
#include "among_art.h"
#include "ble_party.h"
#include "game_hockey.h"
#include "game_maze.h"
#include "game_rlgl.h"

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

inline Rgb playerColor(uint8_t pid) {
  switch (pid % 4) {
    case 0: return { 30, 235, 255};  // P1 Cyan
    case 1: return {255,  45, 195};  // P2 Pink
    case 2: return {255, 220,  20};  // P3 Yellow
    default: return { 60, 255,  60}; // P4 Lime
  }
}

inline void drawHoldOverlay(float pairProgress) {
  if (pairProgress <= 0.02f) return;
#if defined(ATOM_SINGLE_LED) && ATOM_SINGLE_LED
  uint8_t v = static_cast<uint8_t>(40 + pairProgress * 215.0f);
  strip.setPixelColor(0, strip.Color(0, v, 255));
  strip.show();
  return;
#endif
  // Fill LEDs from bottom row up as the 4-second BLE pair hold charges!
  uint8_t litLeds = static_cast<uint8_t>(pairProgress * 25.0f);
  if (litLeds > 25) litLeds = 25;
  strip.clear();
  for (uint8_t i = 0; i < litLeds; ++i) {
    uint8_t idx = 24 - i;  // Bottom-up fill
    uint32_t c = (pairProgress > 0.78f) ? strip.Color(80, 255, 120)
                                        : strip.Color(20, 190, 255);
    strip.setPixelColor(idx, c);
  }
  strip.show();
}

inline void drawPictureWithHold(uint8_t picIdx, bool isImpostor, uint8_t animPhase,
                                float pairProgress, uint32_t) {
  if (pairProgress > 0.05f) {
    drawHoldOverlay(pairProgress);
    return;
  }
  drawPicture(picIdx, isImpostor, animPhase);
}

inline void drawMenu(uint8_t selectedGame,
                     uint8_t playerCount,
                     uint8_t myId,
                     bool isHost,
                     uint8_t animPhase,
                     float pairProgress) {
  if (pairProgress > 0.05f) {
    drawHoldOverlay(pairProgress);
    return;
  }

  strip.clear();
#if defined(ATOM_SINGLE_LED) && ATOM_SINGLE_LED
  strip.setPixelColor(0, selectedGame == 0 ? strip.Color(255, 30, 30) : strip.Color(30, 220, 255));
  strip.show();
  return;
#endif

  if (selectedGame == 0) {
    // Game 0 icon: iconic Red/Cyan Among Us crewmate!
    const ColorTheme& col = COLORS[(animPhase / 3) % 4];
    const PostureDef& pos = POSTURES[0];
    for (uint8_t y = 0; y < 5; ++y) {
      for (uint8_t x = 0; x < 5; ++x) {
        char ch = pos.sprite5[y][x];
        if (ch == 'B')      strip.setPixelColor(xyToIndex(x, y), toNeoColor(col.ledMain));
        else if (ch == 'S') strip.setPixelColor(xyToIndex(x, y), toNeoColor(col.ledShadow));
        else if (ch == 'V') strip.setPixelColor(xyToIndex(x, y), strip.Color(130, 235, 255));
      }
    }
  } else if (selectedGame == 1) {
    // Game 1 icon: Animated Neon Air Hockey paddle + bouncing puck!
    uint8_t padX = (animPhase / 2) % 4;  // 0..3
    strip.setPixelColor(xyToIndex(padX, 4), strip.Color(30, 235, 255));
    strip.setPixelColor(xyToIndex(padX + 1, 4), strip.Color(30, 235, 255));
    uint8_t topX = 3 - padX;
    strip.setPixelColor(xyToIndex(topX, 0), strip.Color(255, 50, 140));
    strip.setPixelColor(xyToIndex(topX + 1, 0), strip.Color(255, 50, 140));
    static const uint8_t pxSeq[6] = {1, 2, 3, 2, 1, 0};
    static const uint8_t pySeq[6] = {1, 2, 3, 2, 1, 2};
    uint8_t idx = animPhase % 6;
    strip.setPixelColor(xyToIndex(pxSeq[idx], pySeq[idx]), strip.Color(255, 220, 40));
  } else if (selectedGame == 2) {
    // Game 2 icon: 5x5 Maze labyrinth with cyan runner & green exit!
    static const char* mIcon[5] = {
      "W...W",
      "W.W.W",
      "..W..",
      "W.W.W",
      "W...E"
    };
    for (uint8_t y = 0; y < 5; ++y) {
      for (uint8_t x = 0; x < 5; ++x) {
        if (mIcon[y][x] == 'W')      strip.setPixelColor(xyToIndex(x, y), strip.Color(35, 80, 160));
        else if (mIcon[y][x] == 'E') strip.setPixelColor(xyToIndex(x, y), strip.Color(40, 255, 90));
      }
    }
    uint8_t ry = (animPhase / 2) % 3 + 1;
    strip.setPixelColor(xyToIndex(1, ry), strip.Color(50, 240, 255));
  } else {
    // Game 3 icon: Red Light / Green Light alternating stoplight!
    bool isRed = ((animPhase / 3) & 1) != 0;
    uint32_t c = isRed ? strip.Color(255, 25, 35) : strip.Color(35, 255, 90);
    for (uint8_t y = 1; y <= 3; ++y) {
      for (uint8_t x = 1; x <= 3; ++x) {
        strip.setPixelColor(xyToIndex(x, y), c);
      }
    }
  }

  // Top-left status corner dot: party synced indicator in player color!
  if (playerCount > 1) {
    if (isHost || (animPhase & 1)) {
      strip.setPixelColor(xyToIndex(0, 0), toNeoColor(playerColor(myId)));
    }
  }
  strip.show();
}

inline void drawPairing(BleParty::PairPhase phase,
                        uint8_t discovered,
                        uint8_t myId,
                        uint8_t animPhase) {
  strip.clear();
#if defined(ATOM_SINGLE_LED) && ATOM_SINGLE_LED
  uint32_t c = (phase == BleParty::PAIR_DONE_SYNC) ? strip.Color(40, 255, 90)
                                                   : strip.Color(20, 180, 255);
  strip.setPixelColor(0, c);
  strip.show();
  return;
#endif

  if (phase == BleParty::PAIR_DONE_SYNC) {
    // Bright green checkmark + player color corners!
    static const uint8_t checkPts[6][2] = {{0,2},{1,3},{2,4},{3,3},{4,2},{4,1}};
    for (auto& pt : checkPts) {
      strip.setPixelColor(xyToIndex(pt[0], pt[1]), strip.Color(40, 255, 100));
    }
    strip.setPixelColor(xyToIndex(0, 0), toNeoColor(playerColor(myId)));
    strip.setPixelColor(xyToIndex(4, 0), toNeoColor(playerColor(myId)));
  } else if (phase == BleParty::PAIR_DONE_SOLO) {
    // Amber "1" in center
    strip.setPixelColor(xyToIndex(2, 1), strip.Color(255, 180, 30));
    strip.setPixelColor(xyToIndex(2, 2), strip.Color(255, 180, 30));
    strip.setPixelColor(xyToIndex(2, 3), strip.Color(255, 180, 30));
  } else {
    // Spinning cyan radar around outer perimeter + center dots = discovered count
    static const uint8_t ring[16][2] = {
      {0,0},{1,0},{2,0},{3,0},{4,0},{4,1},{4,2},{4,3},
      {4,4},{3,4},{2,4},{1,4},{0,4},{0,3},{0,2},{0,1}
    };
    uint8_t head = animPhase % 16;
    for (uint8_t k = 0; k < 4; ++k) {
      uint8_t ri = (head + 16 - k) % 16;
      uint8_t b = 255 - k * 55;
      strip.setPixelColor(xyToIndex(ring[ri][0], ring[ri][1]), strip.Color(0, b, 255));
    }
    // Inner 3x3 shows discovered players (1..4) in distinct player colors
    static const uint8_t pPos[4][2] = {{1,1},{3,1},{1,3},{3,3}};
    for (uint8_t i = 0; i < min<uint8_t>(4, discovered); ++i) {
      strip.setPixelColor(xyToIndex(pPos[i][0], pPos[i][1]), toNeoColor(playerColor(i)));
    }
  }
  strip.show();
}

inline void drawHockey(const GameHockey::State& g, float pairProgress, uint32_t) {
  if (pairProgress > 0.08f) {
    drawHoldOverlay(pairProgress);
    return;
  }

  const uint32_t now = millis();
  strip.clear();

#if defined(ATOM_SINGLE_LED) && ATOM_SINGLE_LED
  if (now < g.flashRedUntil) strip.setPixelColor(0, strip.Color(255, 15, 15));
  else if (g.hasBall)        strip.setPixelColor(0, g.isSmash ? strip.Color(255, 120, 0) : strip.Color(255, 255, 255));
  else                       strip.setPixelColor(0, toNeoColor(playerColor(g.ballOwner)));
  strip.show();
  return;
#endif

  // Full flash on life lost or scored
  if (now < g.flashRedUntil) {
    for (uint8_t i = 0; i < 25; ++i) strip.setPixelColor(i, strip.Color(255, 15, 20));
    strip.show();
    return;
  }
  if (now < g.flashGreenUntil) {
    for (uint8_t i = 0; i < 25; ++i) strip.setPixelColor(i, strip.Color(25, 235, 85));
    strip.show();
    return;
  }

  // Match over celebration / defeat
  if (g.matchOver) {
    bool iWon = (g.winnerId == g.myId);
    uint32_t c = iWon ? strip.Color(40, 255, 100) : strip.Color(255, 30, 40);
    if (iWon) {
      // Crown / trophy shape
      static const uint8_t winPts[9][2] = {{0,1},{2,1},{4,1},{0,2},{1,2},{2,2},{3,2},{4,2},{2,3}};
      for (auto& pt : winPts) strip.setPixelColor(xyToIndex(pt[0], pt[1]), c);
    } else {
      // X shape
      for (uint8_t i = 0; i < 5; ++i) {
        strip.setPixelColor(xyToIndex(i, i), c);
        strip.setPixelColor(xyToIndex(4 - i, i), c);
      }
    }
    strip.show();
    return;
  }

  // Row 0: Solo AI paddle OR multiplayer ball-owner indicator
  if (g.playerCount == 1) {
    int aiCol = constrain(static_cast<int>(g.aiPaddleX * 4.0f + 0.5f), 0, 3);
    strip.setPixelColor(xyToIndex(aiCol, 0), strip.Color(255, 45, 95));
    strip.setPixelColor(xyToIndex(aiCol + 1, 0), strip.Color(255, 45, 95));
  } else if (!g.hasBall) {
    // Gentle pulsing top bar in the color of whoever currently has the puck
    uint32_t oc = toNeoColor(playerColor(g.ballOwner));
    if ((now / 220) & 1) {
      strip.setPixelColor(xyToIndex(1, 0), oc);
      strip.setPixelColor(xyToIndex(2, 0), oc);
      strip.setPixelColor(xyToIndex(3, 0), oc);
    } else {
      strip.setPixelColor(xyToIndex(2, 0), oc);
    }
  }

  // Row 4: Your 2-LED paddle controlled smoothly by tilt!
  bool smashReady = (now <= g.smashWindowUntil);
  int padCol = constrain(static_cast<int>(g.paddleX * 4.0f + 0.5f), 0, 3);
  uint32_t pCol = smashReady ? strip.Color(255, 215, 25) : toNeoColor(playerColor(g.myId));
  strip.setPixelColor(xyToIndex(padCol, 4), pCol);
  strip.setPixelColor(xyToIndex(padCol + 1, 4), pCol);

  // Draw puck + subtle tail when on our device
  if (g.hasBall) {
    if (g.trailCount >= 2) {
      int tx = constrain(static_cast<int>(g.trail[1].x * 4.99f), 0, 4);
      int ty = constrain(static_cast<int>(g.trail[1].y * 3.99f), 0, 3);
      strip.setPixelColor(xyToIndex(tx, ty),
                          g.isSmash ? strip.Color(160, 45, 5) : strip.Color(20, 75, 110));
    }
    int bx = constrain(static_cast<int>(g.ballX * 4.99f), 0, 4);
    int by = constrain(static_cast<int>(g.ballY * 3.99f), 0, 3);
    uint32_t bCol = g.isSmash ? strip.Color(255, 95, 15) : strip.Color(255, 255, 240);
    strip.setPixelColor(xyToIndex(bx, by), bCol);
  }

  strip.show();
}

inline void drawMaze(const GameMaze::State& m, uint8_t animPhase,
                     float pairProgress, uint32_t) {
  if (pairProgress > 0.08f) {
    drawHoldOverlay(pairProgress);
    return;
  }

  const uint32_t now = millis();
  strip.clear();

#if defined(ATOM_SINGLE_LED) && ATOM_SINGLE_LED
  strip.setPixelColor(0, m.matchOver ? strip.Color(40, 255, 90) : toNeoColor(playerColor(m.myId)));
  strip.show();
  return;
#endif

  if (now < m.flashRedUntil) {
    for (uint8_t i = 0; i < 25; ++i) strip.setPixelColor(i, strip.Color(255, 20, 20));
    strip.show();
    return;
  }

  if (m.matchOver) {
    bool iWon = (m.winnerId == m.myId);
    uint32_t c = iWon ? strip.Color(40, 255, 100) : strip.Color(255, 30, 40);
    if (iWon) {
      static const uint8_t winPts[9][2] = {{0,1},{2,1},{4,1},{0,2},{1,2},{2,2},{3,2},{4,2},{2,3}};
      for (auto& pt : winPts) strip.setPixelColor(xyToIndex(pt[0], pt[1]), c);
    } else {
      for (uint8_t i = 0; i < 5; ++i) {
        strip.setPixelColor(xyToIndex(i, i), c);
        strip.setPixelColor(xyToIndex(4 - i, i), c);
      }
    }
    strip.show();
    return;
  }

  // Scrolling 5x5 camera centered on my runner (px[myId], py[myId])!
  int cx = m.px[m.myId];
  int cy = m.py[m.myId];

  for (int dy = -2; dy <= 2; ++dy) {
    for (int dx = -2; dx <= 2; ++dx) {
      int gx = cx + dx;
      int gy = cy + dy;
      uint8_t sx = static_cast<uint8_t>(dx + 2);
      uint8_t sy = static_cast<uint8_t>(dy + 2);

      if (gx < 0 || gx >= GameMaze::MAZE_W || gy < 0 || gy >= GameMaze::MAZE_H || m.grid[gy][gx]) {
        strip.setPixelColor(xyToIndex(sx, sy), strip.Color(22, 48, 110));  // Dim blue walls
      }
      if (gx == GameMaze::EXIT_X && gy == GameMaze::EXIT_Y) {
        strip.setPixelColor(xyToIndex(sx, sy),
                            (animPhase & 1) ? strip.Color(50, 255, 110) : strip.Color(150, 255, 90));
      }
      if (m.trapActive && gx == m.trapX && gy == m.trapY) {
        strip.setPixelColor(xyToIndex(sx, sy), strip.Color(255, 45, 25));
      }
      for (uint8_t p = 0; p < m.playerCount; ++p) {
        if (p == m.myId) continue;
        if (m.px[p] == gx && m.py[p] == gy) {
          strip.setPixelColor(xyToIndex(sx, sy), toNeoColor(playerColor(p)));
        }
      }
    }
  }

  // Center pixel (2,2) is YOU (glows gold during Dash!)
  uint32_t meCol = (now < m.dashUntil) ? strip.Color(255, 225, 40)
                                       : toNeoColor(playerColor(m.myId));
  strip.setPixelColor(xyToIndex(2, 2), meCol);
  strip.show();
}

inline void drawRlgl(const GameRlgl::State& r, uint8_t animPhase,
                     float pairProgress, uint32_t) {
  if (pairProgress > 0.08f) {
    drawHoldOverlay(pairProgress);
    return;
  }

  strip.clear();

#if defined(ATOM_SINGLE_LED) && ATOM_SINGLE_LED
  uint32_t sc = (r.light == GameRlgl::LIGHT_GREEN) ? strip.Color(30, 255, 80)
              : (r.light == GameRlgl::LIGHT_YELLOW ? strip.Color(255, 200, 20) : strip.Color(255, 20, 25));
  strip.setPixelColor(0, sc);
  strip.show();
  return;
#endif

  if (r.matchOver) {
    bool iWon = (r.winnerId == r.myId);
    uint32_t c = iWon ? strip.Color(40, 255, 100) : strip.Color(255, 25, 35);
    for (uint8_t i = 0; i < 5; ++i) {
      if (iWon) {
        strip.setPixelColor(xyToIndex(i, 2), c);
        strip.setPixelColor(xyToIndex(2, i), c);
      } else {
        strip.setPixelColor(xyToIndex(i, i), c);
        strip.setPixelColor(xyToIndex(4 - i, i), c);
      }
    }
    strip.show();
    return;
  }

  // Top 2 rows = BIG Traffic Light signal (Green / Yellow / Red)!
  uint32_t lightCol = (r.light == GameRlgl::LIGHT_GREEN)  ? strip.Color(35, 255, 95)
                    : (r.light == GameRlgl::LIGHT_YELLOW) ? strip.Color(255, 205, 25)
                                                          : ((animPhase & 1) ? strip.Color(255, 20, 25) : strip.Color(150, 10, 15));
  for (uint8_t y = 0; y < 2; ++y) {
    for (uint8_t x = 0; x < 5; ++x) {
      strip.setPixelColor(xyToIndex(x, y), lightCol);
    }
  }

  // Bottom 3 rows (15 LEDs) = your progress bar 0..100% (or red X if caught!)
  if (!r.alive[r.myId]) {
    for (uint8_t x = 0; x < 5; ++x) {
      strip.setPixelColor(xyToIndex(x, 3), strip.Color(255, 20, 25));
    }
  } else {
    uint8_t lit = (r.progress[r.myId] * 15) / 100;
    uint32_t pc = toNeoColor(playerColor(r.myId));
    for (uint8_t i = 0; i < lit; ++i) {
      uint8_t y = 4 - (i / 5);
      uint8_t x = i % 5;
      strip.setPixelColor(xyToIndex(x, y), pc);
    }
  }

  strip.show();
}

}  // namespace RendererAtom

#endif  // TARGET_M5ATOM_LITE
