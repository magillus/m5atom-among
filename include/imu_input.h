#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdint.h>

#if defined(TARGET_M5ATOMS3R)
#include <M5Unified.h>
#elif defined(TARGET_M5ATOM_LITE)
#include <Wire.h>
#endif

namespace ImuInput {

static constexpr uint32_t MENU_HOLD_MS = 1400;  // Hold 1.4s..3.9s + release -> return to menu
static constexpr uint32_t PAIR_HOLD_MS = 4000;  // Hold >4.0s -> trigger BLE multi-player pairing!

struct InputState {
  float tiltX = 0.0f;           // -1.0 (left) .. +1.0 (right)
  float tiltY = 0.0f;           // -1.0 (up)   .. +1.0 (down)
  float motionDelta = 0.0f;     // Instantaneous IMU shake/movement magnitude (g)
  int8_t menuTiltStep = 0;      // -1 left, +1 right, 0 idle (edge-triggered)

  bool isHeld = false;
  uint32_t holdMs = 0;
  float pairProgress = 0.0f;    // 0.0..1.0 as button is held from 0.4s -> 4.0s

  bool shortClick = false;      // Single click (<1.4s)
  bool menuHoldRelease = false; // Held 1.4s..3.9s then released
  bool pairTrigger = false;     // Fires once when hold crosses 4.0s!
  bool imuAvailable = false;
};

static InputState state;
static bool     prevHeld          = false;
static uint32_t pressStartMs      = 0;
static bool     pairFiredThisHold = false;
static bool     tiltArmed         = true;
static uint32_t lastTiltStepMs    = 0;
static float    prevAx = 0.0f, prevAy = 0.0f, prevAz = 1.0f;
static bool     hasPrevAccel      = false;

// Serial remote-control overrides for automated hardware testing
static bool     injClick          = false;
static bool     injMenu           = false;
static bool     injPair           = false;
static int8_t   injTiltStep       = 0;
static float    injTiltX          = 0.0f;
static float    injTiltY          = 0.0f;
static uint32_t injTiltUntilMs    = 0;
static float    injShake          = 0.0f;
static uint32_t injShakeUntilMs   = 0;

inline void injectClick() { injClick = true; }
inline void injectMenu()  { injMenu  = true; }
inline void injectPair()  { injPair  = true; }
inline void injectTiltStep(int8_t dir) { injTiltStep = dir; }
inline void injectTilt(float tx, float ty, uint32_t durMs = 1500) {
  injTiltX = constrain(tx, -1.0f, 1.0f);
  injTiltY = constrain(ty, -1.0f, 1.0f);
  injTiltUntilMs = millis() + durMs;
}
inline void injectShake(float mag, uint32_t durMs = 450) {
  injShake = max(0.0f, mag);
  injShakeUntilMs = millis() + durMs;
}

#if defined(TARGET_M5ATOM_LITE)
static constexpr uint8_t ATOM_BTN_PIN  = 39;
static constexpr uint8_t MPU_SDA       = 25;
static constexpr uint8_t MPU_SCL       = 21;
static constexpr uint8_t MPU6886_ADDR  = 0x68;
static bool rawBtnState   = false;
static bool debouncedBtn  = false;
static uint32_t btnEdgeMs = 0;

inline bool mpuWriteReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU6886_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

inline bool initMpu6886() {
  Wire.begin(MPU_SDA, MPU_SCL);
  Wire.setClock(400000);
  Wire.beginTransmission(MPU6886_ADDR);
  Wire.write(0x75);  // WHO_AM_I
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU6886_ADDR, static_cast<uint8_t>(1)) != 1) return false;
  uint8_t id = Wire.read();
  if (id != 0x19 && id != 0x68 && id != 0x70) return false;

  // Wake MPU6886, +/-4g accel range
  mpuWriteReg(0x6B, 0x00);
  delay(10);
  mpuWriteReg(0x1C, 0x08);  // ACCEL_CONFIG: +/-4g (8192 LSB/g)
  mpuWriteReg(0x1D, 0x03);  // DLPF ~44 Hz
  return true;
}

inline bool readMpu6886Accel(float& ax, float& ay, float& az) {
  Wire.beginTransmission(MPU6886_ADDR);
  Wire.write(0x3B);  // ACCEL_XOUT_H
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU6886_ADDR, static_cast<uint8_t>(6)) != 6) return false;
  int16_t rx = (static_cast<int16_t>(Wire.read()) << 8) | Wire.read();
  int16_t ry = (static_cast<int16_t>(Wire.read()) << 8) | Wire.read();
  int16_t rz = (static_cast<int16_t>(Wire.read()) << 8) | Wire.read();
  ax = rx / 8192.0f;
  ay = ry / 8192.0f;
  az = rz / 8192.0f;
  return true;
}
#endif

inline void init() {
#if defined(TARGET_M5ATOMS3R)
  state.imuAvailable = M5.Imu.isEnabled();
  Serial.printf("[IMU] AtomS3R BMI270: %s\n", state.imuAvailable ? "OK" : "NOT FOUND");
#elif defined(TARGET_M5ATOM_LITE)
  pinMode(ATOM_BTN_PIN, INPUT);
  state.imuAvailable = initMpu6886();
  Serial.printf("[IMU] Atom MPU6886: %s\n", state.imuAvailable ? "OK" : "NOT FOUND (button-only fallback)");
#endif
}

inline bool readButtonHeld() {
#if defined(TARGET_M5ATOMS3R)
  M5.update();
  return M5.BtnA.isPressed();
#elif defined(TARGET_M5ATOM_LITE)
  bool raw = (digitalRead(ATOM_BTN_PIN) == LOW);
  uint32_t now = millis();
  if (raw != rawBtnState) {
    rawBtnState = raw;
    btnEdgeMs = now;
  }
  if ((now - btnEdgeMs) >= 28) {
    debouncedBtn = rawBtnState;
  }
  return debouncedBtn;
#endif
}

inline const InputState& update() {
  state.shortClick      = false;
  state.menuHoldRelease = false;
  state.pairTrigger     = false;
  state.menuTiltStep    = 0;

  const uint32_t now = millis();

  // 1) Read & filter IMU tilt
  float ax = 0.0f, ay = 0.0f, az = 1.0f;
  bool gotAccel = false;
#if defined(TARGET_M5ATOMS3R)
  if (state.imuAvailable) {
    gotAccel = M5.Imu.getAccel(&ax, &ay, &az);
  }
#elif defined(TARGET_M5ATOM_LITE)
  if (state.imuAvailable) {
    gotAccel = readMpu6886Accel(ax, ay, az);
  }
#endif

  if (gotAccel) {
    // Track movement delta for Red Light / Green Light shake & freeze detection
    if (hasPrevAccel) {
      float dm = fabsf(ax - prevAx) + fabsf(ay - prevAy) + fabsf(az - prevAz);
      state.motionDelta = state.motionDelta * 0.45f + dm * 0.55f;
    }
    prevAx = ax; prevAy = ay; prevAz = az;
    hasPrevAccel = true;

    // Map +/-0.55g (~33 deg wrist tilt) smoothly to -1.0 .. +1.0
    float targetX = constrain(-ax / 0.55f, -1.0f, 1.0f);
    float targetY = constrain( ay / 0.55f, -1.0f, 1.0f);
    // Responsive low-pass filter
    state.tiltX = state.tiltX * 0.65f + targetX * 0.35f;
    state.tiltY = state.tiltY * 0.65f + targetY * 0.35f;

    // Discrete menu tilt gesture: require clear ~32 deg wrist tilt and return toward level
    // (prevents accidental scrolling when sitting slightly propped on a USB-C cable)
    if (fabsf(state.tiltX) < 0.25f) {
      tiltArmed = true;
    } else if (tiltArmed && fabsf(state.tiltX) > 0.56f && (now - lastTiltStepMs) > 350) {
      state.menuTiltStep = (state.tiltX > 0.0f) ? 1 : -1;
      tiltArmed = false;
      lastTiltStepMs = now;
    }
  } else {
    state.motionDelta *= 0.6f;
  }

  // Apply serial-injected test inputs when active
  if (now < injTiltUntilMs) {
    state.tiltX = injTiltX;
    state.tiltY = injTiltY;
  }
  if (now < injShakeUntilMs) {
    state.motionDelta = max(state.motionDelta, injShake);
  }
  if (injTiltStep != 0) {
    state.menuTiltStep = injTiltStep;
    injTiltStep = 0;
  }

  // 2) Button hold / click / >4s pairing detector
  bool held = readButtonHeld();
  state.isHeld = held;

  if (held && !prevHeld) {
    pressStartMs = now;
    pairFiredThisHold = false;
    state.holdMs = 0;
    state.pairProgress = 0.0f;
  } else if (held) {
    state.holdMs = now - pressStartMs;
    if (state.holdMs >= 400) {
      state.pairProgress = constrain(
          static_cast<float>(state.holdMs - 400) / static_cast<float>(PAIR_HOLD_MS - 400),
          0.0f, 1.0f);
    } else {
      state.pairProgress = 0.0f;
    }
    if (!pairFiredThisHold && state.holdMs >= PAIR_HOLD_MS) {
      pairFiredThisHold = true;
      state.pairTrigger = true;
    }
  } else if (!held && prevHeld) {
    uint32_t heldDur = now - pressStartMs;
    if (!pairFiredThisHold) {
      if (heldDur >= MENU_HOLD_MS) {
        state.menuHoldRelease = true;
      } else {
        state.shortClick = true;
      }
    }
    state.holdMs = 0;
    state.pairProgress = 0.0f;
  }

  if (injClick) { state.shortClick = true;      injClick = false; }
  if (injMenu)  { state.menuHoldRelease = true; injMenu  = false; }
  if (injPair)  { state.pairTrigger = true;     injPair  = false; }

  prevHeld = held;
  return state;
}

inline const InputState& current() { return state; }

}  // namespace ImuInput
