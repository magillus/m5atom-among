# M5Atom Party Arcade (1–4 Players BLE + IMU + Echo Base Audio)

A multi-game PlatformIO firmware suite for **M5AtomS3R** (128×128 IPS LCD + BMI270 IMU + optional Atomic Echo Base speaker) and **M5Atom Matrix / Lite** (5×5 SK6812 RGB LED matrix + MPU6886 IMU) with **1–4 player BLE multiplayer** and a **tilt-controlled game menu**.

## PlatformIO Environments

| Environment | Target Board | Features |
|---|---|---|
| `m5atoms3r` | **M5AtomS3R** (ESP32-S3, 8MB Flash / 8MB PSRAM) | 128×128 IPS LCD, BMI270 IMU, 4-player BLE |
| `m5atoms3r_echo` | **M5AtomS3R + Atomic Echo Base** (ES8311) | Same as `m5atoms3r` + synthesized 16-bit PCM audio (auto-detects Echo Base; safely silent if detached) |
| `m5atom_lite` | **M5Atom Matrix / Lite** (ESP32-PICO-D4) | 5×5 RGB LED Matrix (GPIO 27), MPU6886 IMU (SDA 25 / SCL 21), 4-player BLE |

## Controls & 1–4 Player BLE Pairing

- **Tilt Left / Right (in Menu):** Pick between the 4 games.
- **Single Click:** Launch selected game / in-game action (Among Us roll, Air Hockey Power Smash, Maze Dash + Trap, Red/Green tap).
- **Hold 1.5s–3.9s + Release:** Return to the Game Menu (syncs all paired players).
- **Hold > 4 Seconds (all players together):** Enters **BLE Party Pairing**!
  - All devices holding >4s discover each other (up to **4 players**), deterministically elect **P1 (Host)** (preferring M5AtomS3R), form a low-latency BLE star link, and flash **SYNCED!**.
  - **P1 (Host)** tilts to pick the game (live-mirrored on all paired devices) and clicks to launch everyone simultaneously.

## Included Games

1. **Random Among Us (`game 0`)** — 100 unique curated crewmates across 18 colors, 20 postures, 12 hats, 6 backdrops, **1-in-10 Impostor reveal** with red alert + iconic dark sci-fi Impostor sting, and 100 unique synthesized Echo Base character sounds. Syncs rolls across all paired devices.
2. **Tilt Air Hockey / Ping-Pong (`game 1`)** — Tilt left/right to slide your paddle, single-click near impact for a **Power Smash**! Plays Solo vs AI or **2–4 players over BLE** where the puck physically flies off the top of your screen onto the next player's device (aim left/center/right in 3P/4P!).
3. **Tilt Maze Runner (`game 2`)** — Race through a shared procedural 11×11 maze (full map + live opponents on AtomS3R; 5×5 scrolling camera on Atom Matrix). Tilt 4-way to run, click to **Dash** and drop a sabotage slow-trap for opponents!
4. **Red Light / Green Light (`game 3`)** — Shake/tilt during **Green Light** to race to 100%; **FREEZE completely still** on **Red Light** or the IMU catches you with the Impostor sting!

## Serial Test Commands (`115200` baud)

Every device accepts newline-terminated commands over USB Serial for remote play & testing:

```text
status        # Print live state, BLE player count/ID, IMU status, and game telemetry
pair          # Trigger >4s BLE multi-player pairing
left / right  # Tilt menu left/right or tilt game control
up / down     # Tilt forward/back (Maze Runner)
tilt <x> <y>  # Override virtual IMU tilt (-1.0..1.0) for 1.5s
shake [g]     # Inject virtual IMU shake magnitude (Red/Green Light)
click         # Single button click
menu          # Return to Game Menu
game <0-3>    # Directly launch game 0..3 (Host/Solo)
```

## Build & Flash

```bash
pio run -j 4
pio run -e m5atoms3r_echo -t upload
pio run -e m5atom_lite -t upload
```
