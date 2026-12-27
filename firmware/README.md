# SentCTF badge firmware

Firmware 2.0.0-rc1 for the Rev 1.1 SentCTF ESP32-S3 badge (ESP32-S3-WROOM-1-N8, 1.3" I²C OLED, 4-key D-pad, 3 RGB LEDs, IR eyes, MAX17048, Qwiic). The player defaults to SH1106; SSD1306 is selectable. Confirm the module on a real board before release.

**Practice edition · not yet tested on physical boards.** [Badge Studio](../studio/README.md) · [USB protocol](../studio/PROTOCOL.md) · [First-board checks](../studio/FIRST-ARTICLE.md)

Use Studio for the extended identity and privacy fields, primary QR, layouts, idle companion, monochrome artwork, power profiles, opt-in contact access and compatible player updates. Host and badge exchange requests, not raw GPIO writes. Confirm what is shown on the badge, not just the browser.

## Features
| Menu | What's inside |
|---|---|
| Name tag (home) | Handle, team, role, contacts met, flags solved, battery. UP = my QR, DOWN = swap cards |
| Meet people | IR + ESP-NOW card swap (both players see the same 4-digit code and both press OK), contact book with QR, nearby badges (BLE), quick messages, event bulletins, 10 achievements, CSV/vCard export over USB (needs OK on the badge) |
| Challenges | 10 hardware puzzles: buttons, UART pads, USB console, IR beacon, BLE, Morse LEDs, firmware strings, Qwiic key, offline Wi-Fi trail map, team swaps |
| Games | Snake, Echo Paws, IR Duel, Rock Paper Claw, Pocket Sentinel pet, Spark Tag (with leaderboard), Cloud Cub, Brick Patrol |
| Tools | ESP-NOW link meter, badge-only BLE scan, IR bench, I2C scanner, USB↔J5 UART bridge, Qwiic logic trace (VCD), TOTP demo (public test key only), USB data helpers (hex/b64/rot13/crc/sha256), system health |
| Security Lab | Sentinel Radar, Wi-Fi Tripwire, BLE Spam Detector, Wireless Dashboard, USB HID Demo, IoT Playground, IR Analyser, Lion Portal |
| Remote Control | Doomscroll, Universal IR, Learn IR, Camera Shutter, Media Controller, USB Macro Pad |
| Settings | Handle, team, role, LED level/effect, contrast, sleep timer, IR/BLE on/off, beacon clock, self-test, factory reset |

Controls: UP/DOWN move, OK select, BACK back, **hold BACK = home**. Any key wakes the badge from sleep.
Hold **OK while tapping RESET** for factory test/provisioning mode.

## Lion Portal · one guest, no app

Open **Security Lab → Lion Portal**. Entering the screen does not start Wi-Fi. Press OK to open a password-protected, offline SentCTF hotspot for up to one minute. Use the network name and temporary key on the OLED. Open the phone's Wi-Fi sign-in notice, or enter `http://192.168.4.1/` directly while connected. Some phones may switch away from networks without internet access. No certificate or account is needed. Never accept a certificate warning. BACK stops the hotspot; the next start generates new credentials.

The browser offers a fictional Pocket Lion pairing joke. Neither choice leaves the page or pairs anything. No Apple, Android or other BLE accessory is imitated. This is a standalone, local, one-guest experience, separate from the Trail Map puzzle. The desktop and Studio simulators do not create a real network.

## Layout
```
include/pins.h      every GPIO (matches the Rev 1.1 pin map)
src/core/           app, menus, screen, storage format, USB console
src/apps/           games, challenges, diagnostics
src/net/            card exchange, IR/radio packet formats, events
src/hal/            ESP32-S3 drivers: OLED, RMT IR + LEDs, BLE, ESP-NOW, Wi-Fi AP, LittleFS, sleep
sim/                desktop Badge Lab (same C++ app core, mock radio/sensors)
test/               unit tests + full event rehearsal
tools/              host build script, Wokwi image merge
```

## Build
| Target | Command | Use |
|---|---|---|
| badge | `pio run -e badge` | player badges |
| beacon | `pio run -e beacon` | organiser beacon (a spare badge) |
| lamp | `pio run -e lamp` | spare R1 badge, boots at training lamp consent screen |
| ranger | `pio run -e ranger` | Ranger Key Qwiic station (ESP32-S3-DevKitC-1) |
| devkit | `pio run -e devkit` | same as badge, for a breadboard DevKitC-1 N8 |
| sim | `pio run -e sim` | Wokwi image (SSD1306 OLED, fake battery) |

Flash with `pio run -e badge -t upload` from this directory. **Do not use the old browser installer to install this build.** Player/devkit use native TinyUSB CDC and HID together. If the port changes, reselect it. For ROM recovery hold BOOT, tap RESET, release BOOT and upload on the ROM port. Do not erase flash, change the partition table or upload a filesystem image. Lab settings and IR records use independent LittleFS files. Player journal schema 1 is loaded into memory and saved as schema 2 on the next save; back up first and do not downgrade without a plan. The event NVS format is separate. Radio data v2 is not compatible with old peers. Standardise the builds before an event.

## Test without hardware
- `python tools/native.py` – unit tests (buttons, QR, storage recovery, IR timing, pairing with packet loss, all challenges, games, 22 000 random key presses).
- `python tools/native.py --sim` – rebuild the desktop engine before simulation or rehearsal.
- `python test/lifecycle_windows.py` – optional Windows simulator memory and handle soak.
- `python test/rehearsal.py` – full event run-through on the real app code.
- `Run-Badge-Lab.cmd` – two-player desktop simulator. Badge A: W/S/A/D (Q = home). Badge B: arrow keys (Enter = home).
- Wokwi (VS Code extension, licence required): `pio run -e sim`, then *Wokwi: Start Simulator* (`wokwi.toml`, `diagram.json`). BLE, deep sleep and badge-to-badge IR are not simulated.

## Event flags
This build contains ten practice challenges. The public tests exercise their answers, so do not reuse them for a competition. No event pack or attendee information is included.

## First real badge checklist
These can't be proven in software. Check them on the first assembled board:
1. Check VDD, GND, SCK, SDA against the actual module before applying power. Inspect the entire image for clipping or shift and test contrast. SH1106 uses offset 2; hold UP + DOWN while tapping RESET to switch controller mode if needed.
2. RGB LEDs show red/green/blue in that order in factory mode (WS2812 GRB order).
3. IR: badge-to-badge swap and duel range (aim for 1–2 m), factory IR loopback with paper.
4. Battery % and mV look sane; badge sleeps at ~2 % on battery; every D-pad key wakes it.
5. USB serial re-enumerates; `help` answers in a terminal. Close it and test Studio S2 consent and app-only updates on a recoverable spare, not the old installer.
6. Two badges: ESP-NOW swap, Nearby (BLE), Spark Tag, quick messages.
7. Trail Map hotspot opens on a phone; Blue Note works in nRF Connect.
8. Current draw: idle, BLE Nearby, Wi-Fi hotspot, sleep.

## Notes
- Badge-to-badge public data remains unencrypted. HID requests authenticated bonding. The training lamp adds an optional application authentication check on its private Wi-Fi link.
- Wireless views report aggregate counts without retaining nearby identities. Use sensing and controls only in authorised spaces with your own devices. No active interference tools. Never enter real credentials into the simulator.
- Third-party code: QR Code generator by Project Nayuki (MIT), NimBLE-Arduino (Apache-2.0).
