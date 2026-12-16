#pragma once

#if defined(TARGET_M5ATOMS3R) && defined(ENABLE_ECHO_BASE)

#include <Arduino.h>
#include <M5Unified.h>
#include <math.h>
#include <stdint.h>
#include "among_art.h"

namespace AmongAudio {

using namespace AmongArt;

static constexpr uint32_t SAMPLE_RATE = 22050;
static constexpr size_t   MAX_SAMPLES = 36000;  // Up to ~1.63s of crisp 16-bit mono PCM
static constexpr float    TWO_PI_F    = 6.28318530718f;

static int16_t* pcmBuf[2]  = {nullptr, nullptr};
static uint8_t  activeSlot = 0;
static bool     echoFound  = false;
static bool     audioReady = false;

inline uint32_t hashAudio(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return x;
}

// Fast smooth limiter so small Echo Base speaker stays loud & clean without harsh clipping
inline int16_t softClip(float s) {
  if (s > 1.5f) s = 1.5f;
  if (s < -1.5f) s = -1.5f;
  // Cubic soft saturation: x - x^3 / 6.75
  float y = s - (s * s * s) / 6.75f;
  if (y > 1.0f) y = 1.0f;
  if (y < -1.0f) y = -1.0f;
  return static_cast<int16_t>(y * 28500.0f);
}

inline float oscWave(float phase, uint8_t waveType) {
  float p = phase - floorf(phase);  // 0..1
  switch (waveType % 4) {
    case 0:  // Pure sine
      return sinf(p * TWO_PI_F);
    case 1:  // Warm triangle
      return (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
    case 2:  // Soft chiptune square (25% duty pulse, gentle)
      return (p < 0.25f) ? 0.78f : -0.32f;
    default: // Warm sawtooth
      return 2.0f * p - 1.0f;
  }
}

inline float whiteNoise(uint32_t& rng) {
  rng = rng * 1664525u + 1013904223u;
  return (static_cast<int32_t>(rng >> 16) / 32768.0f) - 1.0f;
}

inline bool probeEchoBase() {
  // Atomic Echo Base ES8311 codec lives at I2C 0x18 on AtomS3R external pins (SDA=38, SCL=39)
  m5gfx::i2c::i2c_temporary_switcher_t backup(1, GPIO_NUM_38, GPIO_NUM_39);
  uint8_t dummy = 0;
  bool ok = M5.In_I2C.readRegister(0x18, 0xFD, &dummy, 1, 100000);
  backup.restore();
  return ok;
}

inline void configureM5Config(m5::M5Unified::config_t& cfg) {
  // Automatically maps AtomS3R I2S (BCK=8, WS=6, DOUT=5, DIN=7) + ES8311 + PI4IOE amp enable
  cfg.external_speaker.atomic_echo = true;
}

inline void init() {
  echoFound = probeEchoBase();
  M5.Speaker.setVolume(108);

  for (int i = 0; i < 2; ++i) {
    pcmBuf[i] = static_cast<int16_t*>(ps_malloc(MAX_SAMPLES * sizeof(int16_t)));
    if (!pcmBuf[i]) {
      pcmBuf[i] = static_cast<int16_t*>(malloc(MAX_SAMPLES * sizeof(int16_t)));
    }
  }
  audioReady = (pcmBuf[0] != nullptr && pcmBuf[1] != nullptr) && M5.Speaker.isEnabled();

  Serial.printf("[Audio] Echo Base ES8311: %s | Speaker enabled: %s | Buffer: %s\n",
                echoFound ? "DETECTED" : "not detected (silent fallback)",
                M5.Speaker.isEnabled() ? "YES" : "NO",
                audioReady ? "OK" : "FAIL");
}

inline bool isEchoDetected() { return echoFound; }

inline void playBuffer(size_t sampleCount) {
  if (!audioReady || sampleCount == 0) return;
  if (sampleCount > MAX_SAMPLES) sampleCount = MAX_SAMPLES;

  M5.Speaker.stop(0);
  uint32_t waitStart = millis();
  while (M5.Speaker.isPlaying(0) && (millis() - waitStart < 30)) {
    delay(1);
  }
  M5.Speaker.playRaw(pcmBuf[activeSlot], sampleCount, SAMPLE_RATE, false, 1, 0, true);
  activeSlot ^= 1;
}

// ---------------------------------------------------------------------------
// SPECIAL IMPOSTOR REVEAL STING!
// Iconic Among Us dark sci-fi suspense sting:
//   1) Metallic shing + deep sub-bass drop
//   2) Menacing detuned dark brass/synth swell with minor-2nd + tritone horror chord
//   3) Dramatic 3-hit descending horror pulse ("dun-dun-DUNNN!")
// ---------------------------------------------------------------------------
inline void playImpostorSound(uint8_t colorIdx) {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 33000;  // ~1.50 seconds

  // Slight pitch variation by color so every Impostor still feels organic (0.94x..1.06x)
  const float pitchScale = 0.94f + (colorIdx % 7) * 0.02f;
  const float fSub  = 110.0f * pitchScale;  // Low A2 rumble (audible on mini speaker!)
  const float fBase = 220.0f * pitchScale;  // A3 dark brass root
  const float fMin2 = 233.1f * pitchScale;  // Bb3 eerie minor-2nd clash!
  const float fTri  = 311.1f * pitchScale;  // Eb4 iconic horror tritone!
  const float fHigh = 622.3f * pitchScale;  // Eb5 metallic shiver!

  float pSub = 0, pBase = 0, pMin2 = 0, pTri = 0, pHigh = 0, pHit = 0;
  uint32_t rng = 0x5051A309u ^ (static_cast<uint32_t>(colorIdx) * 7919u);

  for (size_t i = 0; i < total; ++i) {
    const float t = static_cast<float>(i) / SAMPLE_RATE;
    float mix = 0.0f;

    // 1) Initial sharp metallic slash + sub-drop (0.00s .. 0.22s)
    if (t < 0.22f) {
      float env = expf(-t * 16.0f);
      float dropFreq = (520.0f * expf(-t * 11.0f) + 95.0f) * pitchScale;
      pHit += dropFreq / SAMPLE_RATE;
      float metallic = sinf(pHit * TWO_PI_F) * 0.6f + whiteNoise(rng) * 0.35f * expf(-t * 32.0f);
      mix += metallic * env * 0.95f;
    }

    // 2) Main ominous Impostor horror brass swell (0.05s .. 1.05s)
    if (t >= 0.05f && t < 1.15f) {
      float lt = t - 0.05f;
      float attack  = (lt < 0.06f) ? (lt / 0.06f) : 1.0f;
      float release = expf(-lt * 2.1f);
      float tremolo = 0.85f + 0.15f * sinf(TWO_PI_F * 6.5f * lt);
      float bend    = 1.0f - 0.045f * lt;  // Ominous slow downward pitch sag

      pSub  += (fSub  * bend) / SAMPLE_RATE;
      pBase += (fBase * bend) / SAMPLE_RATE;
      pMin2 += (fMin2 * bend) / SAMPLE_RATE;
      pTri  += (fTri  * bend) / SAMPLE_RATE;
      pHigh += (fHigh * (1.0f + 0.008f * sinf(TWO_PI_F * 9.0f * lt))) / SAMPLE_RATE;

      float sub  = oscWave(pSub, 1) * 0.42f;
      float root = (oscWave(pBase, 3) * 0.55f + sinf(pBase * TWO_PI_F) * 0.45f) * 0.36f;
      float clash = oscWave(pMin2, 3) * 0.26f + oscWave(pTri, 1) * 0.28f;
      float eerie = sinf(pHigh * TWO_PI_F) * 0.16f * expf(-lt * 3.0f);

      mix += (sub + root + clash + eerie) * attack * release * tremolo * 1.15f;
    }

    // 3) Dramatic 3-hit sting tail: "dun - dun - DUNNN!" (0.72s .. 1.48s)
    static const float hitStarts[3] = {0.72f, 0.90f, 1.08f};
    static const float hitFreqs[3]  = {293.7f, 277.2f, 220.0f};  // D4 -> C#4 -> A3
    static const float hitDecay[3]  = {14.0f, 14.0f, 5.2f};
    static const float hitAmp[3]    = {0.58f, 0.62f, 0.92f};

    for (int h = 0; h < 3; ++h) {
      if (t >= hitStarts[h]) {
        float ht = t - hitStarts[h];
        if (ht < 0.42f) {
          float henv = ((ht < 0.01f) ? (ht / 0.01f) : 1.0f) * expf(-ht * hitDecay[h]);
          float f = hitFreqs[h] * pitchScale;
          float s1 = sinf(TWO_PI_F * f * ht);
          float s2 = oscWave(f * 0.5f * ht, 3) * 0.55f;
          float s3 = sinf(TWO_PI_F * (f * 1.414f) * ht) * 0.25f;  // Tritone bite
          mix += (s1 + s2 + s3) * henv * hitAmp[h];
        }
      }
    }

    out[i] = softClip(mix);
  }

  playBuffer(total);
}

// ---------------------------------------------------------------------------
// 100 UNIQUE CREWMATE SOUNDS (one distinct musical/SFX signature per picIdx 0..99)
// Posture determines the fun sound family; picIdx + colorIdx + hatIdx personalize
// the pitch key, melody motif, waveform timbre, vibrato, and hat sparkle!
// ---------------------------------------------------------------------------
inline void playCrewmateSound(uint8_t picIdx) {
  if (!audioReady) return;
  const AmongPicture& pic = PICTURES[picIdx];
  const uint32_t h1 = hashAudio(static_cast<uint32_t>(picIdx) * 131u + 17u);
  const uint32_t h2 = hashAudio(static_cast<uint32_t>(picIdx) * 977u + 53u);

  // Pentatonic scale frequencies (C4..G5) — always pleasant and distinct on a small speaker
  static const float PENTA[12] = {
    329.6f, 369.9f, 392.0f, 440.0f, 493.9f, 523.3f,
    587.3f, 659.3f, 739.9f, 784.0f, 880.0f, 987.8f
  };

  const float rootFreq = PENTA[(pic.colorIdx + (h1 % 5)) % 12] * (0.95f + ((h2 % 11) * 0.01f));
  const uint8_t wave   = (h1 >> 4) % 4;
  const uint8_t notes  = 3 + ((h1 >> 8) % 3);  // 3..5 unique notes in motif

  int16_t* out = pcmBuf[activeSlot];
  size_t total = 15500;  // ~0.70s default
  uint32_t rng = h2 | 1u;

  const uint8_t pos = pic.postureIdx;

  // Customize duration by posture
  if (pos == 8 || pos == 12 || pos == 18 || pos == 19) {
    total = 21000;  // ~0.95s for Dead Body, Report, MedScan, Meeting
  } else if (pos == 9 || pos == 10 || pos == 15) {
    total = 18500;  // ~0.84s for Ghost, Venting, Dancing
  }

  float phase = 0.0f;
  float phase2 = 0.0f;

  // Build a unique 5-step melodic interval table for this specific picIdx
  static const float INTERVALS[8] = {1.0f, 1.122f, 1.260f, 1.335f, 1.498f, 1.682f, 2.0f, 0.891f};
  float motif[5];
  for (int n = 0; n < 5; ++n) {
    motif[n] = INTERVALS[(h1 >> (n * 3)) & 7];
  }

  for (size_t i = 0; i < total; ++i) {
    const float t   = static_cast<float>(i) / SAMPLE_RATE;
    const float dur = static_cast<float>(total) / SAMPLE_RATE;
    const float u   = t / dur;  // 0..1 normalized time
    float sample    = 0.0f;

    if (pos == 8) {
      // DEAD BODY: classic cartoon "bonk + sad wah-waaah" descending slide!
      if (t < 0.14f) {
        float env = expf(-t * 24.0f);
        float f = rootFreq * (1.8f - t * 6.0f);
        phase += f / SAMPLE_RATE;
        sample = oscWave(phase, 2) * env * 0.9f + whiteNoise(rng) * expf(-t * 50.0f) * 0.4f;
      } else {
        float lt = t - 0.14f;
        int step = min(2, static_cast<int>(lt / 0.25f));
        float st = lt - step * 0.25f;
        static const float sadRatios[3] = {1.0f, 0.944f, 0.84f};
        float f = rootFreq * sadRatios[step] * (step == 2 ? (1.0f - st * 0.45f) : 1.0f);
        float vib = 1.0f + 0.03f * sinf(TWO_PI_F * 6.0f * lt);
        phase += (f * vib) / SAMPLE_RATE;
        float env = ((st < 0.015f) ? (st / 0.015f) : 1.0f) * expf(-st * (step == 2 ? 3.5f : 5.5f));
        sample = (oscWave(phase, 1) * 0.7f + oscWave(phase * 2.0f, 0) * 0.3f) * env * 0.85f;
      }
    } else if (pos == 9) {
      // GHOST: spooky floating theremin shimmer with dreamy vibrato
      float f = rootFreq * (1.15f + 0.35f * sinf(TWO_PI_F * 1.4f * t) + 0.06f * sinf(TWO_PI_F * 9.5f * t));
      phase += f / SAMPLE_RATE;
      phase2 += (f * 1.5f) / SAMPLE_RATE;
      float env = sinf(3.14159f * u);
      sample = (sinf(phase * TWO_PI_F) * 0.75f + sinf(phase2 * TWO_PI_F) * 0.25f) * env * 0.85f;
    } else if (pos == 10) {
      // VENTING: metallic clank + air whoosh + sneaky low blip
      if (t < 0.18f) {
        float env = expf(-t * 22.0f);
        float clank = sinf(TWO_PI_F * (rootFreq * 2.1f) * t) + sinf(TWO_PI_F * (rootFreq * 2.93f) * t);
        sample = (clank * 0.45f + whiteNoise(rng) * 0.55f) * env;
      } else if (t < 0.52f) {
        float lt = t - 0.18f;
        float env = sinf(3.14159f * (lt / 0.34f));
        float whooshFreq = 300.0f + 700.0f * (lt / 0.34f);
        phase += whooshFreq / SAMPLE_RATE;
        sample = (whiteNoise(rng) * 0.35f + oscWave(phase, 0) * 0.4f) * env * 0.75f;
      } else {
        float lt = t - 0.52f;
        float f = rootFreq * (0.75f + 0.5f * (lt / 0.32f));
        phase += f / SAMPLE_RATE;
        sample = oscWave(phase, 2) * expf(-lt * 10.0f) * 0.8f;
      }
    } else if (pos == 12 || pos == 19) {
      // REPORT! / EMERGENCY MEETING: iconic urgent 2-tone klaxon / alert chime!
      int pulse = static_cast<int>(t / 0.22f);
      float pt = t - pulse * 0.22f;
      if (pulse < 4 && pt < 0.16f) {
        float f = rootFreq * ((pulse % 2 == 0) ? 1.5f : 1.122f);
        phase += f / SAMPLE_RATE;
        phase2 += (f * 1.5f) / SAMPLE_RATE;
        float env = ((pt < 0.008f) ? (pt / 0.008f) : 1.0f) * expf(-pt * 8.0f);
        sample = (oscWave(phase, 2) * 0.65f + oscWave(phase2, 0) * 0.35f) * env * 0.9f;
      }
    } else if (pos == 18) {
      // MEDBAY SCAN: futuristic sci-fi hum + ascending holographic data bleeps
      float humFreq = rootFreq * (0.65f + 0.25f * u);
      phase += humFreq / SAMPLE_RATE;
      float bleepStep = floorf(t / 0.11f);
      float bt = t - bleepStep * 0.11f;
      float bleepFreq = rootFreq * (1.2f + 0.18f * bleepStep);
      phase2 += bleepFreq / SAMPLE_RATE;
      float benv = (bt < 0.06f) ? expf(-bt * 28.0f) : 0.0f;
      float env = sinf(3.14159f * u);
      sample = (oscWave(phase, 1) * 0.42f * env + sinf(phase2 * TWO_PI_F) * 0.55f * benv);
    } else if (pos == 5 || pos == 13 || pos == 14) {
      // JUMPING / EJECTED / ZERO-G: bubbly space boing / pitch-glide laser!
      float f = (pos == 5)
                    ? rootFreq * (0.85f + 1.15f * sinf(3.14159f * u))
                    : rootFreq * (1.6f * expf(-u * 1.3f) + 0.45f);
      f *= (1.0f + 0.04f * sinf(TWO_PI_F * (12.0f + (h1 % 6)) * t));
      phase += f / SAMPLE_RATE;
      float env = ((u < 0.04f) ? (u / 0.04f) : 1.0f) * expf(-u * 2.4f);
      sample = (oscWave(phase, wave) * 0.72f + sinf(phase * 2.0f * TWO_PI_F) * 0.28f) * env * 0.9f;
    } else if (pos == 17) {
      // SLEEPING: soft gentle lullaby rising/falling dream chime
      int idx = (t < dur * 0.5f) ? 0 : 1;
      float lt = idx == 0 ? t : (t - dur * 0.5f);
      float f = rootFreq * (idx == 0 ? 1.0f : 0.75f);
      phase += f / SAMPLE_RATE;
      float env = sinf(3.14159f * min(1.0f, lt / (dur * 0.5f)));
      sample = sinf(phase * TWO_PI_F) * env * 0.7f;
    } else {
      // STANDING / WALKING / SPRINTING / SNEAKING / SITTING / DANCING / WAVING:
      // Unique 3..5 note character voice / chiptune melody per picIdx!
      float stepDur = (dur - 0.08f) / notes;
      int n = static_cast<int>(t / stepDur);
      if (n < notes) {
        float nt = t - n * stepDur;
        float nu = nt / stepDur;
        float glide = (pos == 4 || pos == 15) ? (1.0f + 0.14f * nu)
                     : (pos == 6 ? (1.0f - 0.08f * nu) : (1.0f + 0.05f * sinf(TWO_PI_F * 8.0f * nt)));
        float f = rootFreq * motif[n] * glide;
        phase += f / SAMPLE_RATE;
        phase2 += (f * 2.0f) / SAMPLE_RATE;
        float atk = (nt < 0.008f) ? (nt / 0.008f) : 1.0f;
        float dec = expf(-nu * (pos == 6 ? 5.0f : 2.6f));
        sample = (oscWave(phase, wave) * 0.72f + oscWave(phase2, 0) * 0.22f) * atk * dec * 0.88f;
      }
    }

    // Add a cute high-pitched hat sparkle ping at the tail for characters wearing a hat!
    if (POSTURES[pos].allowHat && pic.hatIdx > 0) {
      float sparkStart = dur - 0.16f;
      if (t >= sparkStart) {
        float st = t - sparkStart;
        float hatFreq = 1100.0f + pic.hatIdx * 95.0f;
        float senv = expf(-st * 22.0f);
        sample += sinf(TWO_PI_F * hatFreq * st) * senv * 0.28f;
      }
    }

    out[i] = softClip(sample);
  }

  playBuffer(total);
}

inline void playForPicture(uint8_t picIdx, bool isImpostor) {
  if (isImpostor) {
    playImpostorSound(PICTURES[picIdx].colorIdx);
  } else {
    playCrewmateSound(picIdx);
  }
}

// ---------------------------------------------------------------------------
// MENU, PAIRING & TILT AIR HOCKEY SFX
// ---------------------------------------------------------------------------
inline void playMenuTick(uint8_t idx) {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 2200;  // ~100ms crisp UI tick
  const float f = 540.0f + idx * 140.0f;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    float env = expf(-t * 36.0f);
    out[i] = softClip(sinf(TWO_PI_F * f * t) * env * 0.7f);
  }
  playBuffer(total);
}

inline void playPairCharge(uint8_t step) {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 2600;  // ~118ms rising charge pulse
  const float f = 320.0f + step * 95.0f;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    float env = sinf(3.14159f * (static_cast<float>(i) / total));
    out[i] = softClip((oscWave(f * t, 1) * 0.65f + sinf(TWO_PI_F * f * 2.0f * t) * 0.25f) * env * 0.7f);
  }
  playBuffer(total);
}

inline void playSyncSuccess(uint8_t playerCount) {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 14000;  // ~0.63s joyful arpeggio
  static const float notes[4] = {523.3f, 659.3f, 784.0f, 1046.5f};
  uint8_t count = min<uint8_t>(4, max<uint8_t>(2, playerCount));
  float stepDur = 0.11f;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    int n = min<int>(count - 1, static_cast<int>(t / stepDur));
    float nt = t - n * stepDur;
    float env = expf(-nt * (n == count - 1 ? 5.0f : 12.0f));
    float f = notes[n];
    out[i] = softClip((sinf(TWO_PI_F * f * t) * 0.7f + oscWave(f * 2.0f * t, 1) * 0.25f) * env * 0.85f);
  }
  playBuffer(total);
}

inline void playPaddleHit(bool isSmash) {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = isSmash ? 6800 : 2800;
  float phase = 0.0f;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    if (isSmash) {
      float f = 920.0f * expf(-t * 9.0f) + 210.0f;
      phase += f / SAMPLE_RATE;
      float env = expf(-t * 10.0f);
      out[i] = softClip((oscWave(phase, 2) * 0.7f + sinf(phase * 2.0f * TWO_PI_F) * 0.35f) * env * 0.95f);
    } else {
      float f = 680.0f * expf(-t * 18.0f) + 260.0f;
      phase += f / SAMPLE_RATE;
      float env = expf(-t * 24.0f);
      out[i] = softClip(sinf(phase * TWO_PI_F) * env * 0.85f);
    }
  }
  playBuffer(total);
}

inline void playWallBounce() {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 1500;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    out[i] = softClip(sinf(TWO_PI_F * 410.0f * t) * expf(-t * 42.0f) * 0.55f);
  }
  playBuffer(total);
}

inline void playBallPass() {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 4200;
  float phase = 0.0f;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    float u = static_cast<float>(i) / total;
    float f = 420.0f + 780.0f * u;
    phase += f / SAMPLE_RATE;
    float env = sinf(3.14159f * u);
    out[i] = softClip(sinf(phase * TWO_PI_F) * env * 0.6f);
  }
  playBuffer(total);
}

inline void playMissLife() {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 9500;
  uint32_t rng = 0xDEADBEEFu;
  float phase = 0.0f;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    float f = 220.0f * expf(-t * 4.5f) + 65.0f;
    phase += f / SAMPLE_RATE;
    float env = expf(-t * 6.5f);
    out[i] = softClip((oscWave(phase, 3) * 0.65f + whiteNoise(rng) * 0.35f) * env * 0.95f);
  }
  playBuffer(total);
}

inline void playMatchEnd(bool won) {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 17500;
  const float notesWin[4]  = {523.3f, 659.3f, 784.0f, 1046.5f};
  const float notesLose[4] = {392.0f, 369.9f, 329.6f, 261.6f};
  const float* seq = won ? notesWin : notesLose;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    int n = min(3, static_cast<int>(t / 0.16f));
    float nt = t - n * 0.16f;
    float f = seq[n];
    float env = expf(-nt * (n == 3 ? 3.5f : 9.0f));
    out[i] = softClip((oscWave(f * t, 1) * 0.7f + sinf(TWO_PI_F * f * 2.0f * t) * 0.25f) * env * 0.9f);
  }
  playBuffer(total);
}

inline void playMazeStep() {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = 950;
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    out[i] = softClip(sinf(TWO_PI_F * 580.0f * t) * expf(-t * 62.0f) * 0.4f);
  }
  playBuffer(total);
}

inline void playLightCue(uint8_t lightPhase) {
  if (!audioReady) return;
  int16_t* out = pcmBuf[activeSlot];
  const size_t total = (lightPhase == 2) ? 6200 : 3800;
  const float f = (lightPhase == 0) ? 740.0f : (lightPhase == 1 ? 520.0f : 230.0f);
  for (size_t i = 0; i < total; ++i) {
    float t = static_cast<float>(i) / SAMPLE_RATE;
    float env = expf(-t * (lightPhase == 2 ? 7.5f : 14.0f));
    uint8_t w = (lightPhase == 2) ? 2 : 0;
    out[i] = softClip(oscWave(f * t, w) * env * 0.8f);
  }
  playBuffer(total);
}

}  // namespace AmongAudio

#endif  // TARGET_M5ATOMS3R && ENABLE_ECHO_BASE
