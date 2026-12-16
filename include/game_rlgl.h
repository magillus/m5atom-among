#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdint.h>
#include "ble_party.h"

namespace GameRlgl {

static constexpr uint8_t MAX_PLAYERS = BleParty::MAX_PLAYERS;

enum LightPhase : uint8_t {
  LIGHT_GREEN  = 0,
  LIGHT_YELLOW = 1,
  LIGHT_RED    = 2,
};

enum SoundEvent : uint8_t {
  SFX_NONE = 0,
  SFX_GREEN,
  SFX_YELLOW,
  SFX_RED,
  SFX_CAUGHT,   // Uses dramatic Impostor sting!
  SFX_WIN,
  SFX_LOSE,
};

struct State {
  uint8_t playerCount = 1;
  uint8_t myId        = 0;
  bool    isHost      = true;

  LightPhase light        = LIGHT_GREEN;
  uint8_t    lightSeq     = 0;
  uint32_t   lightStartMs = 0;
  uint32_t   nextSwitchMs = 0;

  float   myProgressF     = 0.0f;  // 0..100
  uint8_t progress[MAX_PLAYERS];
  bool    alive[MAX_PLAYERS];
  uint8_t lastSentProg    = 0;

  bool     matchOver      = false;
  uint8_t  winnerId       = 255;   // 0..3 player, 254 = nobody survived, 255 = ongoing
  uint32_t lastStepMs     = 0;
  uint32_t rng            = 0x99887766u;
  float    liveMotion     = 0.0f;

  SoundEvent pendingSfx   = SFX_NONE;
};

static State st;

inline uint32_t nextRand() {
  st.rng = st.rng * 1664525u + 1013904223u;
  return st.rng;
}

inline void broadcastLight() {
  if (!BleParty::isConnected() || !st.isHost) return;
  BleParty::PartyPacket pkt{};
  pkt.type = BleParty::PKT_RLGL_LIGHT;
  pkt.d0   = static_cast<uint8_t>(st.light);
  pkt.d1   = st.lightSeq;
  BleParty::sendPacket(pkt);
}

inline void broadcastMyState() {
  if (!BleParty::isConnected()) return;
  BleParty::PartyPacket pkt{};
  pkt.type = BleParty::PKT_RLGL_STATE;
  pkt.d0   = st.myId;
  pkt.d1   = st.progress[st.myId];
  pkt.d2   = st.alive[st.myId] ? 1 : 0;
  pkt.d3   = st.winnerId;
  BleParty::sendPacket(pkt);
}

inline void setLight(LightPhase nextPhase, uint8_t seq) {
  st.light        = nextPhase;
  st.lightSeq     = seq;
  st.lightStartMs = millis();
  if (nextPhase == LIGHT_GREEN) {
    st.nextSwitchMs = st.lightStartMs + 2200u + (nextRand() % 2000u);
    st.pendingSfx   = SFX_GREEN;
  } else if (nextPhase == LIGHT_YELLOW) {
    st.nextSwitchMs = st.lightStartMs + 550u;
    st.pendingSfx   = SFX_YELLOW;
  } else {
    st.nextSwitchMs = st.lightStartMs + 1900u + (nextRand() % 1400u);
    st.pendingSfx   = SFX_RED;
  }
}

inline void start(uint8_t numPlayers, uint8_t myPlayerId, bool hostRole, uint32_t seed) {
  st.playerCount  = max<uint8_t>(1, min<uint8_t>(MAX_PLAYERS, numPlayers));
  st.myId         = myPlayerId;
  st.isHost       = hostRole || (st.playerCount == 1);
  st.rng          = seed ? seed : 0x42421337u;
  st.myProgressF  = 0.0f;
  st.lastSentProg = 0;
  st.matchOver    = false;
  st.winnerId     = 255;
  st.liveMotion   = 0.0f;
  st.lastStepMs   = millis();

  for (uint8_t i = 0; i < MAX_PLAYERS; ++i) {
    st.progress[i] = 0;
    st.alive[i]    = (i < st.playerCount);
  }
  setLight(LIGHT_GREEN, 1);
}

inline void checkMultiplayerSurvivorWin() {
  // Only Host decides survivor victory so simultaneous eliminations never disagree
  if (st.playerCount <= 1 || st.matchOver || !st.isHost) return;
  uint8_t aliveCount = 0;
  uint8_t lastAlive  = 254;
  for (uint8_t i = 0; i < st.playerCount; ++i) {
    if (st.alive[i]) {
      ++aliveCount;
      lastAlive = i;
    }
  }
  if (aliveCount <= 1) {
    st.matchOver  = true;
    st.winnerId   = lastAlive;
    st.pendingSfx = (st.winnerId == st.myId) ? SFX_WIN : SFX_LOSE;
    broadcastMyState();
  }
}

inline void eliminateSelf() {
  if (!st.alive[st.myId] || st.matchOver) return;
  st.alive[st.myId] = false;
  st.pendingSfx     = SFX_CAUGHT;
  if (st.playerCount == 1) {
    st.matchOver = true;
    st.winnerId  = 254;
  } else {
    broadcastMyState();
    checkMultiplayerSurvivorWin();
  }
}

inline void triggerTapClick() {
  if (st.matchOver || !st.alive[st.myId]) return;
  const uint32_t now = millis();
  if (st.light == LIGHT_GREEN || st.light == LIGHT_YELLOW) {
    st.myProgressF = min(100.0f, st.myProgressF + 6.0f);
  } else if (st.light == LIGHT_RED && (now - st.lightStartMs) > 220) {
    // Clicking during RED LIGHT gets you caught!
    eliminateSelf();
  }
}

inline void handlePacket(const BleParty::PartyPacket& pkt) {
  if (pkt.type == BleParty::PKT_RLGL_LIGHT) {
    if (!st.isHost && !st.matchOver) {
      setLight(static_cast<LightPhase>(pkt.d0 % 3), pkt.d1);
    }
  } else if (pkt.type == BleParty::PKT_RLGL_STATE) {
    uint8_t pid = pkt.d0;
    if (pid < MAX_PLAYERS && pid != st.myId) {
      st.progress[pid] = min<uint8_t>(100, pkt.d1);
      st.alive[pid]    = (pkt.d2 != 0);
    }
    if (pkt.d3 != 255 && !st.matchOver) {
      st.matchOver  = true;
      st.winnerId   = pkt.d3;
      st.pendingSfx = (st.winnerId == st.myId) ? SFX_WIN : SFX_LOSE;
    } else if (!st.matchOver) {
      checkMultiplayerSurvivorWin();
    }
  }
}

inline void update(float motionDelta) {
  const uint32_t now = millis();
  float dt = (now - st.lastStepMs) / 1000.0f;
  st.lastStepMs = now;
  if (dt > 0.08f) dt = 0.08f;
  if (dt <= 0.0f) return;

  st.liveMotion = motionDelta;
  if (st.matchOver) return;

  // Host drives the synchronized traffic light cycle
  if (st.isHost && now >= st.nextSwitchMs) {
    LightPhase nxt = (st.light == LIGHT_GREEN)  ? LIGHT_YELLOW
                   : (st.light == LIGHT_YELLOW) ? LIGHT_RED
                                                : LIGHT_GREEN;
    setLight(nxt, static_cast<uint8_t>(st.lightSeq + 1));
    broadcastLight();
  }

  if (!st.alive[st.myId]) return;

  if (st.light == LIGHT_GREEN) {
    // Shaking / tilting rapidly advances your bar!
    if (motionDelta > 0.14f) {
      st.myProgressF = min(100.0f, st.myProgressF + motionDelta * 26.0f * dt);
    }
  } else if (st.light == LIGHT_RED) {
    // 250ms grace period after Red Light starts so hand momentum & BLE latency feel fair
    if ((now - st.lightStartMs) > 250 && motionDelta > 0.28f) {
      eliminateSelf();
      return;
    }
  }

  st.progress[st.myId] = static_cast<uint8_t>(st.myProgressF + 0.5f);

  // Sync progress updates over BLE every 5%
  if (st.progress[st.myId] >= st.lastSentProg + 5 || st.progress[st.myId] == 100) {
    st.lastSentProg = st.progress[st.myId];
    if (st.progress[st.myId] >= 100) {
      st.matchOver  = true;
      st.winnerId   = st.myId;
      st.pendingSfx = SFX_WIN;
    }
    broadcastMyState();
  }
}

inline SoundEvent consumeSfx() {
  SoundEvent e = st.pendingSfx;
  st.pendingSfx = SFX_NONE;
  return e;
}

inline const State& current() { return st; }

}  // namespace GameRlgl
