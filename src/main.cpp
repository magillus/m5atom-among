#include <Arduino.h>
#include <esp_system.h>

#include "among_art.h"

#if defined(TARGET_M5ATOMS3R)
#include "renderer_s3r.h"
namespace ActiveRenderer = RendererS3R;
#elif defined(TARGET_M5ATOM_LITE)
#include "renderer_atom.h"
namespace ActiveRenderer = RendererAtom;
#else
#error "Select a PlatformIO environment: m5atoms3r or m5atom_lite"
#endif

static AmongArt::PictureRandomizer randomizer;
static uint8_t currentPic     = 0;
static bool currentImpostor   = false;
static uint8_t animPhase      = 0;
static uint32_t lastAnimMs    = 0;

static void logPicture(uint8_t idx, bool isImpostor) {
  const auto& pic = AmongArt::PICTURES[idx];
  const auto& col = AmongArt::COLORS[pic.colorIdx];
  const auto& pos = AmongArt::POSTURES[isImpostor ? AmongArt::POSTURE_IMPOSTOR : pic.postureIdx];
  const auto& hat = AmongArt::HATS[pic.hatIdx];
  if (isImpostor) {
    Serial.printf("[Among] #%03u/100 | *** IMPOSTOR! (1/10) *** | Color: %-7s | Hat: %s\n",
                  static_cast<unsigned>(idx + 1), col.name,
                  pos.allowHat ? hat.name : "None");
  } else {
    Serial.printf("[Among] #%03u/100 | CREWMATE | Color: %-7s | Posture: %-9s | Hat: %s\n",
                  static_cast<unsigned>(idx + 1), col.name, pos.name,
                  pos.allowHat ? hat.name : "None");
  }
}

static void showNextRandomPicture(bool withFlash) {
  currentImpostor = randomizer.rollImpostor();
  currentPic = currentImpostor ? randomizer.next() : randomizer.nextCrewmate();

  const auto& pic = AmongArt::PICTURES[currentPic];

#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  // Start the dramatic Impostor sting simultaneously with the red alert flash!
  if (currentImpostor) {
    AmongAudio::playForPicture(currentPic, true);
  }
#endif

  if (withFlash) {
    if (currentImpostor) {
      ActiveRenderer::playImpostorAlert();
    } else {
      ActiveRenderer::playShuffleFlash(AmongArt::COLORS[pic.colorIdx]);
    }
  }

#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)
  if (!currentImpostor) {
    AmongAudio::playForPicture(currentPic, false);
  }
#endif

  animPhase = 0;
  lastAnimMs = millis();
  ActiveRenderer::drawPicture(currentPic, currentImpostor, animPhase);
  logPicture(currentPic, currentImpostor);
}

void setup() {
  Serial.begin(115200);
  ActiveRenderer::init();

  // Seed randomizer using ESP32 hardware TRNG
  uint32_t seed = esp_random() ^ micros();
  randomizer.begin(seed);

  showNextRandomPicture(false);
}

void loop() {
  if (ActiveRenderer::wasButtonPressed()) {
    showNextRandomPicture(true);
    return;
  }

  // Gentle idle animation (faster red pulse on Impostor!)
  uint32_t now = millis();
  uint32_t interval = currentImpostor ? 260 : 450;
  if (now - lastAnimMs >= interval) {
    lastAnimMs = now;
    ++animPhase;
    ActiveRenderer::drawPicture(currentPic, currentImpostor, animPhase);
  }

  delay(8);
}
