#include <Arduino.h>
#include <esp_system.h>
#include <stdlib.h>
#include <string.h>

#include "among_art.h"
#include "ble_party.h"
#include "game_hockey.h"
#include "game_maze.h"
#include "game_rlgl.h"
#include "imu_input.h"

#if defined(TARGET_M5ATOMS3R)
#include "renderer_s3r.h"
namespace ActiveRenderer = RendererS3R;
#elif defined(TARGET_M5ATOM_LITE)
#include "renderer_atom.h"
namespace ActiveRenderer = RendererAtom;
#else
#error "Select a PlatformIO environment: m5atoms3r, m5atoms3r_echo, or m5atom_lite"
#endif

enum AppState : uint8_t {
  APP_MENU       = 0,
  APP_PAIRING    = 1,
  APP_AMONG_US   = 2,
  APP_AIR_HOCKEY = 3,
  APP_MAZE       = 4,
  APP_RLGL       = 5,
};

enum GameId : uint8_t {
  GAME_AMONG_US   = 0,
  GAME_AIR_HOCKEY = 1,
  GAME_MAZE       = 2,
  GAME_RLGL       = 3,
  GAME_COUNT      = 4,
};

static const char* GAME_NAMES[GAME_COUNT] = {
  "AMONG_US", "AIR_HOCKEY", "MAZE_RUNNER", "RED_GREEN"
};

static AppState appState            = APP_MENU;
static uint8_t  selectedGame        = GAME_AMONG_US;

static AmongArt::PictureRandomizer randomizer;
static uint8_t  currentPic          = 0;
static bool     currentImpostor     = false;

static uint8_t  animPhase           = 0;
static uint32_t lastAnimMs          = 0;
static uint32_t lastFrameMs         = 0;
static uint32_t pairResultShownAt   = 0;
static bool     pairResultHandled   = false;
static uint8_t  lastChargeStep      = 0;

static char     serialLine[64];
static uint8_t  serialLen           = 0;

// ---- Audio helper wrappers ----
static void sfxMenuTick(uint8_t idx) {
#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  AmongAudio::playMenuTick(idx);
#else
  (void)idx;
#endif
}

static void sfxPairCharge(uint8_t step) {
#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  AmongAudio::playPairCharge(step);
#else
  (void)step;
#endif
}

static void sfxSyncSuccess(uint8_t count) {
#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  AmongAudio::playSyncSuccess(count);
#else
  (void)count;
#endif
}

static void sfxAmong(uint8_t picIdx, bool isImpostor) {
#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  AmongAudio::playForPicture(picIdx, isImpostor);
#else
  (void)picIdx;
  (void)isImpostor;
#endif
}

static void sfxHockey(GameHockey::SoundEvent ev) {
#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  switch (ev) {
    case GameHockey::SFX_HIT:   AmongAudio::playPaddleHit(false); break;
    case GameHockey::SFX_SMASH: AmongAudio::playPaddleHit(true);  break;
    case GameHockey::SFX_WALL:  AmongAudio::playWallBounce();     break;
    case GameHockey::SFX_PASS:  AmongAudio::playBallPass();       break;
    case GameHockey::SFX_MISS:  AmongAudio::playMissLife();       break;
    case GameHockey::SFX_WIN:   AmongAudio::playMatchEnd(true);   break;
    case GameHockey::SFX_LOSE:  AmongAudio::playMatchEnd(false);  break;
    default: break;
  }
#else
  (void)ev;
#endif
}

static void sfxMaze(GameMaze::SoundEvent ev) {
#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  switch (ev) {
    case GameMaze::SFX_STEP:     AmongAudio::playMazeStep();      break;
    case GameMaze::SFX_DASH:     AmongAudio::playPaddleHit(true); break;
    case GameMaze::SFX_TRAP_HIT: AmongAudio::playMissLife();      break;
    case GameMaze::SFX_WIN:      AmongAudio::playMatchEnd(true);  break;
    case GameMaze::SFX_LOSE:     AmongAudio::playMatchEnd(false); break;
    default: break;
  }
#else
  (void)ev;
#endif
}

static void sfxRlgl(GameRlgl::SoundEvent ev) {
#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  switch (ev) {
    case GameRlgl::SFX_GREEN:  AmongAudio::playLightCue(0);          break;
    case GameRlgl::SFX_YELLOW: AmongAudio::playLightCue(1);          break;
    case GameRlgl::SFX_RED:    AmongAudio::playLightCue(2);          break;
    case GameRlgl::SFX_CAUGHT: AmongAudio::playImpostorSound(0);     break;
    case GameRlgl::SFX_WIN:    AmongAudio::playMatchEnd(true);       break;
    case GameRlgl::SFX_LOSE:   AmongAudio::playMatchEnd(false);      break;
    default: break;
  }
#else
  (void)ev;
#endif
}

// ---- Status printer for serial inspection & automated testing ----
static void printStatus() {
  Serial.printf("[STATUS] state=%u game=%u(%s) ble=%u players=%u myId=%u host=%u imu=%u",
                static_cast<unsigned>(appState),
                static_cast<unsigned>(selectedGame),
                GAME_NAMES[selectedGame],
                BleParty::isConnected() ? 1u : 0u,
                static_cast<unsigned>(BleParty::getPlayerCount()),
                static_cast<unsigned>(BleParty::getMyPlayerId()),
                BleParty::isHost() ? 1u : 0u,
                ImuInput::current().imuAvailable ? 1u : 0u);
  if (appState == APP_AMONG_US) {
    Serial.printf(" pic=%u imp=%u", static_cast<unsigned>(currentPic + 1), currentImpostor ? 1u : 0u);
  } else if (appState == APP_AIR_HOCKEY) {
    const auto& g = GameHockey::current();
    Serial.printf(" hasBall=%u owner=%u rally=%u lives=%u,%u,%u,%u over=%u win=%u",
                  g.hasBall ? 1u : 0u, static_cast<unsigned>(g.ballOwner),
                  static_cast<unsigned>(g.rally),
                  g.lives[0], g.lives[1], g.lives[2], g.lives[3],
                  g.matchOver ? 1u : 0u, static_cast<unsigned>(g.winnerId));
  } else if (appState == APP_MAZE) {
    const auto& m = GameMaze::current();
    Serial.printf(" pos=(%u,%u) p0=(%u,%u) p1=(%u,%u) p2=(%u,%u) over=%u win=%u",
                  m.px[m.myId], m.py[m.myId],
                  m.px[0], m.py[0], m.px[1], m.py[1], m.px[2], m.py[2],
                  m.matchOver ? 1u : 0u, static_cast<unsigned>(m.winnerId));
  } else if (appState == APP_RLGL) {
    const auto& r = GameRlgl::current();
    Serial.printf(" light=%u prog=%u,%u,%u alive=%u,%u,%u over=%u win=%u",
                  static_cast<unsigned>(r.light),
                  r.progress[0], r.progress[1], r.progress[2],
                  r.alive[0] ? 1u : 0u, r.alive[1] ? 1u : 0u, r.alive[2] ? 1u : 0u,
                  r.matchOver ? 1u : 0u, static_cast<unsigned>(r.winnerId));
  }
  Serial.println();
}

// ---- Among Us presentation ----
static void presentAmongPicture(uint8_t picIdx, bool isImpostor, bool withFlash) {
  currentPic      = picIdx;
  currentImpostor = isImpostor;
  const auto& pic = AmongArt::PICTURES[currentPic];
  const auto& col = AmongArt::COLORS[pic.colorIdx];
  const auto& pos = AmongArt::POSTURES[isImpostor ? AmongArt::POSTURE_IMPOSTOR : pic.postureIdx];
  const auto& hat = AmongArt::HATS[pic.hatIdx];

  if (isImpostor) {
    sfxAmong(currentPic, true);
  }
  if (withFlash) {
    if (isImpostor) {
      ActiveRenderer::playImpostorAlert();
    } else {
      ActiveRenderer::playShuffleFlash(col);
    }
  }
  if (!isImpostor) {
    sfxAmong(currentPic, false);
  }

  animPhase  = 0;
  lastAnimMs = millis();
  ActiveRenderer::drawPicture(currentPic, currentImpostor, animPhase);

  if (isImpostor) {
    Serial.printf("[Among] #%03u/100 | *** IMPOSTOR! (1/10) *** | Color: %-7s | Hat: %s\n",
                  static_cast<unsigned>(currentPic + 1), col.name,
                  pos.allowHat ? hat.name : "None");
  } else {
    Serial.printf("[Among] #%03u/100 | CREWMATE | Color: %-7s | Posture: %-9s | Hat: %s\n",
                  static_cast<unsigned>(currentPic + 1), col.name, pos.name,
                  pos.allowHat ? hat.name : "None");
  }
}

static void rollAndSyncAmong(bool withFlash) {
  bool imp = randomizer.rollImpostor();
  uint8_t idx = imp ? randomizer.next() : randomizer.nextCrewmate();

  if (BleParty::isConnected()) {
    BleParty::PartyPacket pkt{};
    pkt.type = BleParty::PKT_AMONG_ROLL;
    pkt.d0   = idx;
    pkt.d1   = imp ? 1 : 0;
    pkt.d2   = BleParty::getMyPlayerId();
    BleParty::sendPacket(pkt);
  }
  presentAmongPicture(idx, imp, withFlash);
}

// ---- Launching games & returning to menu ----
static void enterMenu(bool notifyPeers) {
  appState   = APP_MENU;
  animPhase  = 0;
  lastAnimMs = millis();
  if (notifyPeers && BleParty::isConnected()) {
    BleParty::PartyPacket pkt{};
    pkt.type = BleParty::PKT_RETURN_MENU;
    BleParty::sendPacket(pkt);
  }
  ActiveRenderer::drawMenu(selectedGame, BleParty::getPlayerCount(),
                           BleParty::getMyPlayerId(), BleParty::isHost(),
                           animPhase, 0.0f);
  Serial.println("[App] Entered Tilt Game Menu");
}

static void launchGame(uint8_t gameId, uint8_t numPlayers, uint32_t seed, bool broadcast) {
  selectedGame = gameId % GAME_COUNT;
  if (broadcast && BleParty::isConnected()) {
    BleParty::PartyPacket pkt{};
    pkt.type  = BleParty::PKT_START_GAME;
    pkt.d0    = selectedGame;
    pkt.d1    = numPlayers;
    pkt.extra = seed;
    BleParty::sendPacket(pkt);
  }

  if (selectedGame == GAME_AMONG_US) {
    appState = APP_AMONG_US;
    randomizer.begin(seed);
    if (BleParty::isHost()) {
      rollAndSyncAmong(false);
    } else {
      bool imp = randomizer.rollImpostor();
      uint8_t idx = imp ? randomizer.next() : randomizer.nextCrewmate();
      presentAmongPicture(idx, imp, false);
    }
    Serial.println("[App] Launched Game 0: Random Among Us");
  } else if (selectedGame == GAME_AIR_HOCKEY) {
    appState = APP_AIR_HOCKEY;
    GameHockey::start(numPlayers, BleParty::getMyPlayerId(), seed);
    sfxMenuTick(1);
    Serial.printf("[App] Launched Game 1: Tilt Air Hockey (%uP, P%u)\n",
                  static_cast<unsigned>(numPlayers),
                  static_cast<unsigned>(BleParty::getMyPlayerId() + 1));
  } else if (selectedGame == GAME_MAZE) {
    appState = APP_MAZE;
    GameMaze::start(numPlayers, BleParty::getMyPlayerId(), seed);
    sfxMenuTick(2);
    Serial.printf("[App] Launched Game 2: Tilt Maze Runner (%uP, P%u)\n",
                  static_cast<unsigned>(numPlayers),
                  static_cast<unsigned>(BleParty::getMyPlayerId() + 1));
  } else {
    appState = APP_RLGL;
    GameRlgl::start(numPlayers, BleParty::getMyPlayerId(), BleParty::isHost(), seed);
    sfxRlgl(GameRlgl::SFX_GREEN);
    Serial.printf("[App] Launched Game 3: Red Light Green Light (%uP, P%u)\n",
                  static_cast<unsigned>(numPlayers),
                  static_cast<unsigned>(BleParty::getMyPlayerId() + 1));
  }
}

// ---- Serial Remote Command Handler (for automated testing & remote play) ----
static void executeSerialCommand(const char* cmd) {
  if (strcmp(cmd, "status") == 0 || strcmp(cmd, "?") == 0) {
    printStatus();
  } else if (strcmp(cmd, "pair") == 0) {
    Serial.println("[CMD] Triggering >4s BLE pairing");
    ImuInput::injectPair();
  } else if (strcmp(cmd, "click") == 0) {
    Serial.println("[CMD] Click");
    ImuInput::injectClick();
  } else if (strcmp(cmd, "menu") == 0) {
    Serial.println("[CMD] Return to menu");
    ImuInput::injectMenu();
  } else if (strcmp(cmd, "left") == 0) {
    ImuInput::injectTiltStep(-1);
    ImuInput::injectTilt(-0.85f, 0.0f, 700);
  } else if (strcmp(cmd, "right") == 0) {
    ImuInput::injectTiltStep(1);
    ImuInput::injectTilt(0.85f, 0.0f, 700);
  } else if (strcmp(cmd, "up") == 0) {
    ImuInput::injectTilt(0.0f, -0.85f, 700);
  } else if (strcmp(cmd, "down") == 0) {
    ImuInput::injectTilt(0.0f, 0.85f, 700);
  } else if (strncmp(cmd, "tilt ", 5) == 0) {
    float tx = 0.0f, ty = 0.0f;
    sscanf(cmd + 5, "%f %f", &tx, &ty);
    ImuInput::injectTilt(tx, ty, 1500);
    Serial.printf("[CMD] Tilt (%.2f, %.2f)\n", tx, ty);
  } else if (strncmp(cmd, "shake", 5) == 0) {
    float mag = (strlen(cmd) > 6) ? static_cast<float>(atof(cmd + 6)) : 0.85f;
    ImuInput::injectShake(mag, 600);
    Serial.printf("[CMD] Shake %.2fg\n", mag);
  } else if (strncmp(cmd, "game ", 5) == 0) {
    uint8_t g = static_cast<uint8_t>(atoi(cmd + 5)) % GAME_COUNT;
    if (BleParty::isHost()) {
      launchGame(g, BleParty::getPlayerCount(), esp_random() ^ micros(), true);
    } else {
      Serial.println("[CMD] Ignored game launch on non-host client");
    }
  } else if (strcmp(cmd, "help") == 0) {
    Serial.println("[CMD] status | pair | click | menu | left | right | up | down | tilt x y | shake [g] | game 0-3");
  }
}

static void pollSerialCommands() {
  while (Serial.available() > 0) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (serialLen > 0) {
        serialLine[serialLen] = '\0';
        executeSerialCommand(serialLine);
        serialLen = 0;
      }
    } else if (serialLen < sizeof(serialLine) - 1) {
      serialLine[serialLen++] = c;
    }
  }
}

// ---- Process incoming BLE party packets ----
static void processPartyPackets() {
  BleParty::PartyPacket pkt;
  while (BleParty::popPacket(pkt)) {
    if (pkt.senderId == BleParty::getMyPlayerId()) continue;

    // Host relays client packets to all other connected clients (3P/4P star routing!)
    if (BleParty::isHost() && BleParty::isConnected() &&
        pkt.type != BleParty::PKT_HELLO && pkt.type != BleParty::PKT_SYNC_READY) {
      BleParty::relayFromHost(pkt);
    }

    switch (pkt.type) {
      case BleParty::PKT_MENU_SYNC:
        if (appState == APP_MENU && !BleParty::isHost()) {
          selectedGame = pkt.d0 % GAME_COUNT;
          sfxMenuTick(selectedGame);
          Serial.printf("[BLE] Menu synced -> %s\n", GAME_NAMES[selectedGame]);
        }
        break;

      case BleParty::PKT_START_GAME:
        launchGame(pkt.d0, pkt.d1, pkt.extra, false);
        break;

      case BleParty::PKT_RETURN_MENU:
        if (appState != APP_MENU && appState != APP_PAIRING) {
          enterMenu(false);
        }
        break;

      case BleParty::PKT_AMONG_ROLL:
        if (appState == APP_AMONG_US) {
          presentAmongPicture(pkt.d0 % AmongArt::NUM_PICTURES, pkt.d1 != 0, true);
        }
        break;

      case BleParty::PKT_HOCKEY_BALL:
      case BleParty::PKT_HOCKEY_STATE:
        if (appState == APP_AIR_HOCKEY) {
          if (pkt.type == BleParty::PKT_HOCKEY_BALL && pkt.d0 == BleParty::getMyPlayerId()) {
            Serial.printf("[Hockey] Received puck from P%u (rally=%u smash=%u)\n",
                          static_cast<unsigned>(pkt.d1 + 1),
                          static_cast<unsigned>(pkt.extra),
                          static_cast<unsigned>(pkt.d5));
          }
          GameHockey::handlePacket(pkt);
        }
        break;

      case BleParty::PKT_MAZE_POS:
      case BleParty::PKT_MAZE_WIN:
        if (appState == APP_MAZE) {
          GameMaze::handlePacket(pkt);
        }
        break;

      case BleParty::PKT_RLGL_LIGHT:
      case BleParty::PKT_RLGL_STATE:
        if (appState == APP_RLGL) {
          GameRlgl::handlePacket(pkt);
        }
        break;

      default:
        break;
    }
  }
}

void setup() {
  Serial.begin(115200);
  ActiveRenderer::init();
  ImuInput::init();
  BleParty::init();

  randomizer.begin(esp_random() ^ micros());
  enterMenu(false);
  Serial.println("[App] Ready! Type 'help' for serial test commands.");
}

void loop() {
  pollSerialCommands();

  const uint32_t now = millis();
  const auto& input = ImuInput::update();
  BleParty::update();

  // Rising charge audio ticks while holding button >0.4s toward 4s BLE pairing
  if (input.pairProgress > 0.01f && appState != APP_PAIRING) {
    uint8_t step = static_cast<uint8_t>(input.pairProgress * 4.0f) + 1;
    if (step != lastChargeStep) {
      lastChargeStep = step;
      sfxPairCharge(step);
    }
  } else {
    lastChargeStep = 0;
  }

  // Global >4-second hold triggers BLE 1..4 player pairing & synchronization!
  if (input.pairTrigger && appState != APP_PAIRING) {
    appState          = APP_PAIRING;
    pairResultHandled = false;
    animPhase         = 0;
    lastAnimMs        = now;
    BleParty::startPairing();
    return;
  }

  // ---- STATE: BLE PAIRING ----
  if (appState == APP_PAIRING) {
    auto phase = BleParty::getPairPhase();
    if ((phase == BleParty::PAIR_DONE_SYNC || phase == BleParty::PAIR_DONE_SOLO) && !pairResultHandled) {
      pairResultHandled = true;
      pairResultShownAt = now;
      if (phase == BleParty::PAIR_DONE_SYNC) {
        sfxSyncSuccess(BleParty::getPlayerCount());
      } else {
        sfxMenuTick(0);
      }
    }

    if (now - lastAnimMs >= 90) {
      lastAnimMs = now;
      ++animPhase;
      uint8_t dispCount = (phase == BleParty::PAIR_DONE_SYNC)
                              ? BleParty::getPlayerCount()
                              : BleParty::getDiscoveredCount();
      ActiveRenderer::drawPairing(phase, dispCount, BleParty::getMyPlayerId(), animPhase);
    }

    if (pairResultHandled && (now - pairResultShownAt >= 1350)) {
      BleParty::clearPairPhase();
      enterMenu(false);
    }
    delay(8);
    return;
  }

  processPartyPackets();

  // ---- STATE: TILT GAME MENU ----
  if (appState == APP_MENU) {
    if (BleParty::isHost()) {
      if (input.menuTiltStep != 0) {
        selectedGame = (selectedGame + GAME_COUNT + input.menuTiltStep) % GAME_COUNT;
        sfxMenuTick(selectedGame);
        Serial.printf("[Menu] Selected -> %u (%s)\n",
                      static_cast<unsigned>(selectedGame), GAME_NAMES[selectedGame]);
        if (BleParty::isConnected()) {
          BleParty::PartyPacket pkt{};
          pkt.type = BleParty::PKT_MENU_SYNC;
          pkt.d0   = selectedGame;
          BleParty::sendPacket(pkt);
        }
        ActiveRenderer::drawMenu(selectedGame, BleParty::getPlayerCount(),
                                 BleParty::getMyPlayerId(), BleParty::isHost(),
                                 animPhase, input.pairProgress);
      }
      if (input.shortClick) {
        launchGame(selectedGame, BleParty::getPlayerCount(), esp_random() ^ micros(), true);
        return;
      }
    }

    uint32_t redrawInterval = (input.pairProgress > 0.01f) ? 40 : 120;
    if (now - lastAnimMs >= redrawInterval) {
      lastAnimMs = now;
      ++animPhase;
      ActiveRenderer::drawMenu(selectedGame, BleParty::getPlayerCount(),
                               BleParty::getMyPlayerId(), BleParty::isHost(),
                               animPhase, input.pairProgress);
    }
    delay(8);
    return;
  }

  // ---- STATE: GAME 0 - RANDOM AMONG US ----
  if (appState == APP_AMONG_US) {
    if (input.menuHoldRelease) {
      enterMenu(true);
      return;
    }
    if (input.shortClick) {
      rollAndSyncAmong(true);
      return;
    }

    uint32_t interval = (input.pairProgress > 0.01f) ? 45 : (currentImpostor ? 260 : 450);
    if (now - lastAnimMs >= interval) {
      lastAnimMs = now;
      if (input.pairProgress <= 0.01f) ++animPhase;
      ActiveRenderer::drawPictureWithHold(currentPic, currentImpostor, animPhase,
                                          input.pairProgress, input.holdMs);
    }
    delay(8);
    return;
  }

  // ---- STATE: GAME 1 - TILT AIR HOCKEY ----
  if (appState == APP_AIR_HOCKEY) {
    if (input.menuHoldRelease) {
      enterMenu(true);
      return;
    }
    if (input.shortClick) {
      if (GameHockey::current().matchOver) {
        if (BleParty::isHost()) {
          launchGame(GAME_AIR_HOCKEY, BleParty::getPlayerCount(), esp_random() ^ micros(), true);
        }
      } else {
        GameHockey::triggerSmashClick();
      }
    }

    if (now - lastFrameMs >= 20) {
      lastFrameMs = now;
      GameHockey::update(input.tiltX);
      auto ev = GameHockey::consumeSfx();
      if (ev != GameHockey::SFX_NONE) {
        sfxHockey(ev);
      }
      ActiveRenderer::drawHockey(GameHockey::current(), input.pairProgress, input.holdMs);
    }
    delay(4);
    return;
  }

  // ---- STATE: GAME 2 - TILT MAZE RUNNER ----
  if (appState == APP_MAZE) {
    if (input.menuHoldRelease) {
      enterMenu(true);
      return;
    }
    if (input.shortClick) {
      if (GameMaze::current().matchOver) {
        if (BleParty::isHost()) {
          launchGame(GAME_MAZE, BleParty::getPlayerCount(), esp_random() ^ micros(), true);
        }
      } else {
        GameMaze::triggerDashClick();
      }
    }

    if (now - lastFrameMs >= 35) {
      lastFrameMs = now;
      ++animPhase;
      GameMaze::update(input.tiltX, input.tiltY);
      auto ev = GameMaze::consumeSfx();
      if (ev != GameMaze::SFX_NONE) {
        sfxMaze(ev);
      }
      ActiveRenderer::drawMaze(GameMaze::current(), animPhase / 4, input.pairProgress, input.holdMs);
    }
    delay(5);
    return;
  }

  // ---- STATE: GAME 3 - RED LIGHT / GREEN LIGHT ----
  if (appState == APP_RLGL) {
    if (input.menuHoldRelease) {
      enterMenu(true);
      return;
    }
    if (input.shortClick) {
      if (GameRlgl::current().matchOver) {
        if (BleParty::isHost()) {
          launchGame(GAME_RLGL, BleParty::getPlayerCount(), esp_random() ^ micros(), true);
        }
      } else {
        GameRlgl::triggerTapClick();
      }
    }

    if (now - lastFrameMs >= 35) {
      lastFrameMs = now;
      ++animPhase;
      GameRlgl::update(input.motionDelta);
      auto ev = GameRlgl::consumeSfx();
      if (ev != GameRlgl::SFX_NONE) {
        sfxRlgl(ev);
      }
      ActiveRenderer::drawRlgl(GameRlgl::current(), animPhase / 3, input.pairProgress, input.holdMs);
    }
    delay(5);
    return;
  }
}
