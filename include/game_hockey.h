#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdint.h>
#include "ble_party.h"

namespace GameHockey {

static constexpr uint8_t MAX_PLAYERS = BleParty::MAX_PLAYERS;
static constexpr uint8_t START_LIVES = 3;
static constexpr uint8_t TRAIL_LEN   = 5;

enum SoundEvent : uint8_t {
  SFX_NONE = 0,
  SFX_HIT,
  SFX_SMASH,
  SFX_WALL,
  SFX_PASS,
  SFX_MISS,
  SFX_WIN,
  SFX_LOSE,
};

struct TrailPt {
  float x;
  float y;
};

struct State {
  uint8_t playerCount = 1;
  uint8_t myId        = 0;
  uint8_t lives[MAX_PLAYERS] = {START_LIVES, START_LIVES, START_LIVES, START_LIVES};
  uint8_t aiLives     = START_LIVES;

  float paddleX       = 0.5f;
  float paddleHalfW   = 0.19f;
  float aiPaddleX     = 0.5f;

  bool  hasBall       = true;
  uint8_t ballOwner   = 0;
  float ballX         = 0.5f;
  float ballY         = 0.25f;
  float ballVx        = 0.28f;
  float ballVy        = 0.55f;
  bool  isSmash       = false;
  uint16_t rally      = 0;

  uint32_t smashWindowUntil = 0;
  uint32_t flashRedUntil    = 0;
  uint32_t flashGreenUntil  = 0;
  uint32_t serveAtMs        = 0;
  bool     waitingServe     = false;

  bool     matchOver        = false;
  uint8_t  winnerId         = 255;  // 0..3 player, 254 = AI, 255 = ongoing

  TrailPt  trail[TRAIL_LEN];
  uint8_t  trailCount       = 0;
  uint32_t lastStepMs       = 0;
  uint32_t rng              = 0x12345678u;

  SoundEvent pendingSfx     = SFX_NONE;
};

static State st;

inline uint32_t nextRand() {
  uint32_t x = st.rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  st.rng = x ? x : 0xCAFEBABEu;
  return st.rng;
}

inline float randUnit() {
  return (nextRand() & 0xFFFFu) / 65535.0f;
}

inline void clearTrail() {
  st.trailCount = 0;
}

inline void pushTrail(float x, float y) {
  for (int i = TRAIL_LEN - 1; i > 0; --i) {
    st.trail[i] = st.trail[i - 1];
  }
  st.trail[0] = {x, y};
  if (st.trailCount < TRAIL_LEN) ++st.trailCount;
}

inline void serveLocally(uint32_t delayMs) {
  st.hasBall      = true;
  st.ballOwner    = st.myId;
  st.ballX        = 0.30f + randUnit() * 0.40f;
  st.ballY        = 0.16f;
  float dir       = (nextRand() & 1) ? 1.0f : -1.0f;
  st.ballVx       = dir * (0.26f + randUnit() * 0.24f);
  st.ballVy       = 0.62f;
  st.isSmash      = false;
  st.rally        = 0;
  st.waitingServe = (delayMs > 0);
  st.serveAtMs    = millis() + delayMs;
  clearTrail();
}

inline void start(uint8_t numPlayers, uint8_t myPlayerId, uint32_t seed) {
  st.playerCount = max<uint8_t>(1, min<uint8_t>(MAX_PLAYERS, numPlayers));
  st.myId        = myPlayerId;
  st.rng         = seed ? seed : 0x51A7F00Du;
  for (uint8_t i = 0; i < MAX_PLAYERS; ++i) {
    st.lives[i] = (i < st.playerCount) ? START_LIVES : 0;
  }
  st.aiLives          = START_LIVES;
  st.paddleX          = 0.5f;
  st.aiPaddleX        = 0.5f;
  st.matchOver        = false;
  st.winnerId         = 255;
  st.smashWindowUntil = 0;
  st.flashRedUntil    = 0;
  st.flashGreenUntil  = 0;
  st.pendingSfx       = SFX_NONE;
  st.lastStepMs       = millis();

  if (st.myId == 0) {
    serveLocally(700);
  } else {
    st.hasBall      = false;
    st.ballOwner    = 0;
    st.waitingServe = false;
    clearTrail();
  }
}

inline void broadcastState() {
  if (!BleParty::isConnected()) return;
  BleParty::PartyPacket pkt{};
  pkt.type  = BleParty::PKT_HOCKEY_STATE;
  pkt.d0    = st.lives[0];
  pkt.d1    = st.lives[1];
  pkt.d2    = st.lives[2];
  pkt.d3    = st.lives[3];
  pkt.d4    = st.ballOwner;
  pkt.d5    = st.winnerId;
  pkt.extra = st.rally;
  BleParty::sendPacket(pkt);
}

inline uint8_t pickTargetPlayer(float exitX) {
  // Build list of other alive players in clockwise order from myId
  uint8_t alive[MAX_PLAYERS];
  uint8_t n = 0;
  for (uint8_t step = 1; step < st.playerCount; ++step) {
    uint8_t cand = (st.myId + step) % st.playerCount;
    if (st.lives[cand] > 0) {
      alive[n++] = cand;
    }
  }
  if (n == 0) return st.myId;
  if (n == 1) return alive[0];
  if (n == 2) {
    return (exitX < 0.5f) ? alive[1] : alive[0];
  }
  // 3 opponents alive (4-player game): left / center / right aim!
  if (exitX < 0.34f) return alive[2];
  if (exitX > 0.66f) return alive[0];
  return alive[1];
}

inline void passBallTo(uint8_t targetId) {
  st.hasBall   = false;
  st.ballOwner = targetId;
  st.pendingSfx = SFX_PASS;
  clearTrail();

  BleParty::PartyPacket pkt{};
  pkt.type  = BleParty::PKT_HOCKEY_BALL;
  pkt.d0    = targetId;
  pkt.d1    = st.myId;
  pkt.d2    = static_cast<uint8_t>(constrain(st.ballX * 255.0f, 0.0f, 255.0f));
  // Quantize vx (-2.0..+2.0 -> 0..255) and |vy| (0.2..2.2 -> 0..255)
  pkt.d3    = static_cast<uint8_t>(constrain((st.ballVx + 2.0f) * 63.75f, 0.0f, 255.0f));
  pkt.d4    = static_cast<uint8_t>(constrain((fabsf(st.ballVy) - 0.2f) * 127.5f, 0.0f, 255.0f));
  pkt.d5    = st.isSmash ? 1 : 0;
  pkt.extra = st.rally;
  BleParty::sendPacket(pkt);
}

inline void handlePacket(const BleParty::PartyPacket& pkt) {
  if (pkt.type == BleParty::PKT_HOCKEY_BALL) {
    uint8_t targetId = pkt.d0;
    st.ballOwner = targetId;
    st.rally     = static_cast<uint16_t>(pkt.extra);
    if (targetId == st.myId && !st.matchOver && st.lives[st.myId] > 0) {
      // Mirror X & Vx as if players face each other across the table!
      float rx  = 1.0f - (pkt.d2 / 255.0f);
      float rvx = -((pkt.d3 / 63.75f) - 2.0f);
      float rvy = 0.2f + (pkt.d4 / 127.5f);
      st.ballX        = constrain(rx, 0.08f, 0.92f);
      st.ballY        = 0.04f;
      st.ballVx       = constrain(rvx, -1.6f, 1.6f);
      st.ballVy       = constrain(rvy, 0.50f, 1.85f);
      st.isSmash      = (pkt.d5 != 0);
      st.hasBall      = true;
      st.waitingServe = false;
      clearTrail();
    } else {
      st.hasBall = false;
    }
  } else if (pkt.type == BleParty::PKT_HOCKEY_STATE) {
    st.lives[0]  = pkt.d0;
    st.lives[1]  = pkt.d1;
    st.lives[2]  = pkt.d2;
    st.lives[3]  = pkt.d3;
    st.ballOwner = pkt.d4;
    st.winnerId  = pkt.d5;
    st.rally     = static_cast<uint16_t>(pkt.extra);

    if (st.winnerId != 255 && !st.matchOver) {
      st.matchOver = true;
      st.hasBall   = false;
      st.pendingSfx = (st.winnerId == st.myId) ? SFX_WIN : SFX_LOSE;
    } else if (!st.matchOver && st.ballOwner == st.myId && !st.hasBall && st.lives[st.myId] > 0) {
      // It's our turn to serve after another player lost a life!
      serveLocally(850);
    }
  }
}

inline void triggerSmashClick() {
  if (st.matchOver) return;
  st.smashWindowUntil = millis() + 260;
}

inline void update(float tiltX) {
  const uint32_t now = millis();
  float dt = (now - st.lastStepMs) / 1000.0f;
  st.lastStepMs = now;
  if (dt > 0.06f) dt = 0.06f;
  if (dt <= 0.0f) return;

  // Always allow smooth paddle tilting
  float targetPaddle = constrain(0.5f + tiltX * 0.48f, st.paddleHalfW, 1.0f - st.paddleHalfW);
  st.paddleX = st.paddleX * 0.55f + targetPaddle * 0.45f;

  if (st.matchOver || !st.hasBall) return;

  if (st.waitingServe) {
    if (now >= st.serveAtMs) {
      st.waitingServe = false;
    }
    return;
  }

  // Advance puck
  pushTrail(st.ballX, st.ballY);
  st.ballX += st.ballVx * dt;
  st.ballY += st.ballVy * dt;

  // Side walls
  if (st.ballX < 0.05f) {
    st.ballX  = 0.05f;
    st.ballVx = fabsf(st.ballVx);
    st.pendingSfx = SFX_WALL;
  } else if (st.ballX > 0.95f) {
    st.ballX  = 0.95f;
    st.ballVx = -fabsf(st.ballVx);
    st.pendingSfx = SFX_WALL;
  }

  // Solo AI paddle tracking at top
  if (st.playerCount == 1) {
    float aiSpeed = 0.72f + min<float>(0.45f, st.rally * 0.03f);
    float diff = st.ballX - st.aiPaddleX;
    float maxStep = aiSpeed * dt;
    if (fabsf(diff) > maxStep) diff = (diff > 0 ? maxStep : -maxStep);
    st.aiPaddleX = constrain(st.aiPaddleX + diff, 0.17f, 0.83f);
  }

  // Bottom paddle collision (YOUR paddle)
  if (st.ballVy > 0.0f && st.ballY >= 0.85f && st.ballY <= 0.97f) {
    if (fabsf(st.ballX - st.paddleX) <= st.paddleHalfW + 0.075f) {
      bool smash = (now <= st.smashWindowUntil);
      st.isSmash = smash;
      float speedBoost = smash ? 1.32f : 1.045f;
      float newVy = -constrain(fabsf(st.ballVy) * speedBoost, 0.65f, smash ? 1.85f : 1.45f);
      float offset = (st.ballX - st.paddleX) / st.paddleHalfW;  // -1..+1
      float newVx = constrain(st.ballVx * 0.45f + offset * (smash ? 1.35f : 0.95f), -1.55f, 1.55f);
      st.ballY  = 0.845f;
      st.ballVx = newVx;
      st.ballVy = newVy;
      ++st.rally;
      st.smashWindowUntil = 0;
      st.pendingSfx = smash ? SFX_SMASH : SFX_HIT;
    }
  }

  // Missed bottom edge -> lose 1 life!
  if (st.ballY > 1.04f) {
    st.flashRedUntil = now + 380;
    st.pendingSfx    = SFX_MISS;
    if (st.lives[st.myId] > 0) --st.lives[st.myId];

    if (st.playerCount == 1) {
      if (st.lives[0] == 0) {
        st.matchOver  = true;
        st.winnerId   = 254;  // AI wins
        st.pendingSfx = SFX_LOSE;
      } else {
        serveLocally(800);
      }
    } else {
      // Count remaining alive players
      uint8_t aliveCount = 0;
      uint8_t lastAlive  = 255;
      for (uint8_t i = 0; i < st.playerCount; ++i) {
        if (st.lives[i] > 0) {
          ++aliveCount;
          lastAlive = i;
        }
      }
      if (aliveCount <= 1) {
        st.matchOver  = true;
        st.hasBall    = false;
        st.winnerId   = lastAlive;
        st.pendingSfx = (st.winnerId == st.myId) ? SFX_WIN : SFX_LOSE;
        broadcastState();
      } else {
        // Next alive player serves
        uint8_t nextServer = pickTargetPlayer(0.75f);
        st.hasBall   = (nextServer == st.myId);
        st.ballOwner = nextServer;
        broadcastState();
        if (st.hasBall) {
          serveLocally(850);
        }
      }
    }
    return;
  }

  // Top edge -> AI bounce (Solo) OR BLE pass to another player (2..4P)!
  if (st.ballVy < 0.0f && st.ballY <= 0.06f) {
    if (st.playerCount == 1) {
      // Solo AI check
      if (fabsf(st.ballX - st.aiPaddleX) <= 0.19f) {
        st.ballY   = 0.07f;
        st.ballVy  = constrain(fabsf(st.ballVy) * 1.03f, 0.62f, 1.48f);
        float off  = (st.ballX - st.aiPaddleX) / 0.18f;
        st.ballVx  = constrain(st.ballVx * 0.55f + off * 0.85f, -1.35f, 1.35f);
        st.isSmash = false;
        ++st.rally;
        st.pendingSfx = SFX_HIT;
      } else if (st.ballY <= -0.02f) {
        // Player scored on AI!
        st.flashGreenUntil = now + 360;
        if (st.aiLives > 0) --st.aiLives;
        if (st.aiLives == 0) {
          st.matchOver  = true;
          st.winnerId   = 0;
          st.pendingSfx = SFX_WIN;
        } else {
          st.pendingSfx = SFX_PASS;
          serveLocally(750);
        }
      }
    } else {
      // Multiplayer BLE Pass!
      uint8_t target = pickTargetPlayer(st.ballX);
      passBallTo(target);
    }
  }
}

inline SoundEvent consumeSfx() {
  SoundEvent e = st.pendingSfx;
  st.pendingSfx = SFX_NONE;
  return e;
}

inline const State& current() { return st; }

}  // namespace GameHockey
