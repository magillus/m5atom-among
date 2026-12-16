#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdint.h>
#include "ble_party.h"

namespace GameMaze {

static constexpr uint8_t MAX_PLAYERS = BleParty::MAX_PLAYERS;
static constexpr uint8_t MAZE_W      = 11;
static constexpr uint8_t MAZE_H      = 11;
static constexpr uint8_t START_X     = 1;
static constexpr uint8_t START_Y     = 1;
static constexpr uint8_t EXIT_X      = MAZE_W - 2;  // 9
static constexpr uint8_t EXIT_Y      = MAZE_H - 2;  // 9

enum SoundEvent : uint8_t {
  SFX_NONE = 0,
  SFX_STEP,
  SFX_WALL,
  SFX_DASH,
  SFX_TRAP_HIT,
  SFX_WIN,
  SFX_LOSE,
};

struct State {
  uint8_t playerCount = 1;
  uint8_t myId        = 0;

  // 1 = wall, 0 = open path
  uint8_t grid[MAZE_H][MAZE_W];

  uint8_t px[MAX_PLAYERS];
  uint8_t py[MAX_PLAYERS];

  // Optional active Sabotage Trap dropped by another player
  bool     trapActive = false;
  uint8_t  trapX      = 0;
  uint8_t  trapY      = 0;
  uint32_t trapUntil  = 0;

  uint32_t dashUntil     = 0;
  uint32_t dashReadyAt   = 0;
  uint32_t slowedUntil   = 0;
  uint32_t lastMoveMs    = 0;
  uint32_t startMs       = 0;
  uint32_t winElapsedMs  = 0;
  uint32_t flashRedUntil = 0;

  bool     matchOver  = false;
  uint8_t  winnerId   = 255;

  SoundEvent pendingSfx = SFX_NONE;
};

static State st;

inline uint32_t lcgNext(uint32_t& s) {
  s = s * 1664525u + 1013904223u;
  return s;
}

// Deterministic iterative DFS maze generator (identical on all devices given sharedSeed!)
inline void generateMaze(uint32_t seed) {
  for (uint8_t y = 0; y < MAZE_H; ++y) {
    for (uint8_t x = 0; x < MAZE_W; ++x) {
      st.grid[y][x] = 1;  // all walls
    }
  }

  uint8_t stackX[MAZE_W * MAZE_H];
  uint8_t stackY[MAZE_W * MAZE_H];
  int sp = 0;

  uint32_t rng = seed ? seed : 0xA1B2C3D4u;
  st.grid[START_Y][START_X] = 0;
  stackX[sp] = START_X;
  stackY[sp] = START_Y;
  ++sp;

  static const int8_t dx[4] = {0, 2, 0, -2};
  static const int8_t dy[4] = {-2, 0, 2, 0};

  while (sp > 0) {
    uint8_t cx = stackX[sp - 1];
    uint8_t cy = stackY[sp - 1];

    uint8_t dirs[4];
    uint8_t dn = 0;
    for (uint8_t d = 0; d < 4; ++d) {
      int nx = static_cast<int>(cx) + dx[d];
      int ny = static_cast<int>(cy) + dy[d];
      if (nx > 0 && nx < MAZE_W - 1 && ny > 0 && ny < MAZE_H - 1 && st.grid[ny][nx] == 1) {
        dirs[dn++] = d;
      }
    }

    if (dn == 0) {
      --sp;
    } else {
      uint8_t chosen = dirs[(lcgNext(rng) >> 16) % dn];
      uint8_t mx = static_cast<uint8_t>(cx + dx[chosen] / 2);
      uint8_t my = static_cast<uint8_t>(cy + dy[chosen] / 2);
      uint8_t nx = static_cast<uint8_t>(cx + dx[chosen]);
      uint8_t ny = static_cast<uint8_t>(cy + dy[chosen]);
      st.grid[my][mx] = 0;
      st.grid[ny][nx] = 0;
      stackX[sp] = nx;
      stackY[sp] = ny;
      ++sp;
    }
  }

  // Carve 2 extra shortcut loops so multiplayer races have fun overtaking routes!
  for (int k = 0; k < 2; ++k) {
    uint8_t rx = 2 + ((lcgNext(rng) >> 16) % (MAZE_W - 4));
    uint8_t ry = 2 + ((lcgNext(rng) >> 16) % (MAZE_H - 4));
    if (st.grid[ry][rx] == 1) {
      bool horiz = (st.grid[ry][rx - 1] == 0 && st.grid[ry][rx + 1] == 0);
      bool vert  = (st.grid[ry - 1][rx] == 0 && st.grid[ry + 1][rx] == 0);
      if (horiz || vert) st.grid[ry][rx] = 0;
    }
  }
  st.grid[EXIT_Y][EXIT_X] = 0;
}

inline void start(uint8_t numPlayers, uint8_t myPlayerId, uint32_t seed) {
  st.playerCount = max<uint8_t>(1, min<uint8_t>(MAX_PLAYERS, numPlayers));
  st.myId        = myPlayerId;
  generateMaze(seed);
  for (uint8_t i = 0; i < MAX_PLAYERS; ++i) {
    st.px[i] = START_X;
    st.py[i] = START_Y;
  }
  st.trapActive    = false;
  st.dashUntil     = 0;
  st.dashReadyAt   = 0;
  st.slowedUntil   = 0;
  st.flashRedUntil = 0;
  st.matchOver     = false;
  st.winnerId      = 255;
  st.startMs       = millis();
  st.lastMoveMs    = st.startMs;
  st.winElapsedMs  = 0;
  st.pendingSfx    = SFX_NONE;
}

inline void sendMyPos(uint8_t flags, uint8_t trapX = 0, uint8_t trapY = 0) {
  if (!BleParty::isConnected()) return;
  BleParty::PartyPacket pkt{};
  pkt.type = BleParty::PKT_MAZE_POS;
  pkt.d0   = st.myId;
  pkt.d1   = st.px[st.myId];
  pkt.d2   = st.py[st.myId];
  pkt.d3   = flags;
  pkt.d4   = trapX;
  pkt.d5   = trapY;
  BleParty::sendPacket(pkt);
}

inline void triggerDashClick() {
  if (st.matchOver) return;
  uint32_t now = millis();
  if (now < st.dashReadyAt) return;
  st.dashUntil   = now + 1100;
  st.dashReadyAt = now + 3000;
  st.pendingSfx  = SFX_DASH;
  // Drop a sabotage slow-trap at our current tile for opponents!
  sendMyPos(3, st.px[st.myId], st.py[st.myId]);
}

inline void handlePacket(const BleParty::PartyPacket& pkt) {
  if (pkt.type == BleParty::PKT_MAZE_POS) {
    uint8_t pid = pkt.d0;
    if (pid < MAX_PLAYERS && pid != st.myId) {
      st.px[pid] = min<uint8_t>(MAZE_W - 1, pkt.d1);
      st.py[pid] = min<uint8_t>(MAZE_H - 1, pkt.d2);
      if (pkt.d3 & 2) {
        st.trapActive = true;
        st.trapX      = min<uint8_t>(MAZE_W - 1, pkt.d4);
        st.trapY      = min<uint8_t>(MAZE_H - 1, pkt.d5);
        st.trapUntil  = millis() + 3500;
      }
    }
  } else if (pkt.type == BleParty::PKT_MAZE_WIN) {
    if (!st.matchOver) {
      st.matchOver    = true;
      st.winnerId     = pkt.d0;
      st.winElapsedMs = pkt.extra;
      st.pendingSfx   = (st.winnerId == st.myId) ? SFX_WIN : SFX_LOSE;
    }
  }
}

inline void update(float tiltX, float tiltY) {
  if (st.matchOver) return;
  const uint32_t now = millis();
  if (st.trapActive && now >= st.trapUntil) {
    st.trapActive = false;
  }

  uint32_t stepInterval = 175;
  if (now < st.dashUntil)   stepInterval = 95;
  if (now < st.slowedUntil) stepInterval = 380;

  if (now - st.lastMoveMs < stepInterval) return;

  // Choose dominant tilt axis above deadzone
  int8_t dx = 0, dy = 0;
  float ax = fabsf(tiltX);
  float ay = fabsf(tiltY);
  if (ax > 0.28f || ay > 0.28f) {
    if (ax >= ay) dx = (tiltX > 0.0f) ? 1 : -1;
    else          dy = (tiltY > 0.0f) ? 1 : -1;
  }
  if (dx == 0 && dy == 0) return;

  uint8_t cx = st.px[st.myId];
  uint8_t cy = st.py[st.myId];
  int nx = static_cast<int>(cx) + dx;
  int ny = static_cast<int>(cy) + dy;

  // Corner-assist: if primary direction hits wall, try secondary tilt axis if above threshold!
  if (nx < 0 || nx >= MAZE_W || ny < 0 || ny >= MAZE_H || st.grid[ny][nx] != 0) {
    int8_t altDx = 0, altDy = 0;
    if (dx != 0 && ay > 0.22f) altDy = (tiltY > 0.0f) ? 1 : -1;
    if (dy != 0 && ax > 0.22f) altDx = (tiltX > 0.0f) ? 1 : -1;
    if (altDx != 0 || altDy != 0) {
      int anx = static_cast<int>(cx) + altDx;
      int any = static_cast<int>(cy) + altDy;
      if (anx >= 0 && anx < MAZE_W && any >= 0 && any < MAZE_H && st.grid[any][anx] == 0) {
        nx = anx;
        ny = any;
      } else {
        st.lastMoveMs = now;
        return;
      }
    } else {
      st.lastMoveMs = now;
      return;
    }
  }

  st.px[st.myId] = static_cast<uint8_t>(nx);
  st.py[st.myId] = static_cast<uint8_t>(ny);
  st.lastMoveMs  = now;
  st.pendingSfx  = SFX_STEP;

  // Check opponent trap hit
  if (st.trapActive && st.px[st.myId] == st.trapX && st.py[st.myId] == st.trapY) {
    st.trapActive    = false;
    st.slowedUntil   = now + 1800;
    st.flashRedUntil = now + 350;
    st.pendingSfx    = SFX_TRAP_HIT;
  }

  sendMyPos((now < st.dashUntil) ? 1 : 0);

  // Reached Exit Portal!
  if (st.px[st.myId] == EXIT_X && st.py[st.myId] == EXIT_Y) {
    st.matchOver    = true;
    st.winnerId     = st.myId;
    st.winElapsedMs = now - st.startMs;
    st.pendingSfx   = SFX_WIN;

    if (BleParty::isConnected()) {
      BleParty::PartyPacket pkt{};
      pkt.type  = BleParty::PKT_MAZE_WIN;
      pkt.d0    = st.myId;
      pkt.extra = st.winElapsedMs;
      BleParty::sendPacket(pkt);
    }
  }
}

inline SoundEvent consumeSfx() {
  SoundEvent e = st.pendingSfx;
  st.pendingSfx = SFX_NONE;
  return e;
}

inline const State& current() { return st; }

}  // namespace GameMaze
