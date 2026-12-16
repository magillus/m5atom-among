# M5Atom Among Us Picture Randomizer

A PlatformIO firmware project for **M5AtomS3R** and **M5Atom Lite / Matrix** featuring **100 unique Among Us pictures** across **18 classic colors**, **20 postures**, **12 hats**, **6 space/ship backdrops**, and **4 visor styles**.

Pressing the onboard button randomizes to the next picture using a hardware-TRNG-seeded Fisher-Yates shuffled deck (so every press is random without immediate repeats).

## PlatformIO Environments

| Environment | Target Board | Display / LEDs / Audio | Button |
|---|---|---|---|
| `m5atoms3r` | **M5AtomS3R** (ESP32-S3, 8MB Flash / 8MB OPI PSRAM) | 0.85" 128×128 IPS LCD (`M5Unified` + LP5562 backlight) | Screen button (`M5.BtnA` / GPIO 41) |
| `m5atoms3r_echo` | **M5AtomS3R + Atomic Echo Base** (AI Chatbot mic/speaker base) | 128×128 IPS LCD + ES8311 I2S speaker (unique sound per picture + Impostor sting!) | Screen button (`M5.BtnA` / GPIO 41) |
| `m5atom_lite` | **M5Atom Matrix / Lite** (ESP32-PICO-D4) | 5×5 SK6812 RGB LED Matrix on GPIO 27 (`Adafruit NeoPixel`) | Top button (GPIO 39) |

> **Note on M5Atom Lite vs. M5Atom Matrix:** Both boards share the exact same `m5stack-atom` ESP32-PICO-D4 hardware, LED data pin (GPIO 27), and button pin (GPIO 39). By default `m5atom_lite` drives the **5×5 LED matrix** at safe enclosure brightness (`28/255`). If you are flashing a 1-LED M5Atom Lite without a 5×5 matrix, add `-DATOM_SINGLE_LED=1` under `[env:m5atom_lite]` in `platformio.ini`.

## Features

- **100 Unique Curated Pictures** (`include/among_art.h`):
  - **18 Colors:** Red, Blue, Green, Pink, Orange, Yellow, Black, White, Purple, Brown, Cyan, Lime, Maroon, Rose, Banana, Gray, Tan, Coral.
  - **20 Postures:** Standing, Look Left, Walking R/L, Sprinting, Jumping, Sneaking, Sitting, Dead Body (with bone), Ghost, Venting, Impostor Tongue, Report!, Ejected, Zero-G Upside Down, Dancing, Waving, Sleeping (Zzz), Medbay Scan, Emergency Meeting Button.
  - **12 Hats:** None, Crown, Leaf, Halo, Horns, Top Hat, Party Hat, Chef Hat, Flower, Beanie, Antenna, Egg.
  - Dual art sets: hand-crafted **16×16 detailed pixel art** (rendered 6× on the 128×128 LCD with starry gradient backdrops and HUD) and matching **5×5 RGB LED pixel art** with tuned vivid LED colors.
- **1-in-10 Impostor Chance:** Every press has an exact 10% chance to trigger a red **IMPOSTOR!** alert reveal on both LCD and 5×5 LED.
- **Atomic Echo Base Audio (`m5atoms3r_echo`):** When snapped onto the M5Stack AI Chatbot **Atomic Echo Base** (ES8311 codec on I2C `38/39`, I2S `BCK=8, WS=6, DOUT=5, DIN=7`), synthesizes a unique 16-bit PCM signature sound for each of the 100 Among Us characters (tailored to posture, color, and hat) plus the iconic dark sci-fi **Impostor Reveal Sting**!
- **Zero-Flicker LCD Rendering:** Offscreen 16-bit `M5Canvas` on M5AtomS3R with subtle idle star twinkle and zero-G floating bob.
- **Serial Logging:** Outputs each randomized picture (`#idx/100`, color, posture, hat) at `115200` baud.

## Build & Upload

```bash
# Build both environments
pio run

# Upload to M5AtomS3R (standalone)
pio run -e m5atoms3r -t upload

# Upload to M5AtomS3R + Atomic Echo Base (with sound!)
pio run -e m5atoms3r_echo -t upload

# Upload to M5Atom Lite / Matrix (5x5 LED)
pio run -e m5atom_lite -t upload

# Open serial monitor
pio device monitor -b 115200
```
