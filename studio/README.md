# SentCTF Badge Studio · 2.0.0-rc1

**NTU Sentinels**

Hardware designed by Mujabeast with lots n lots of help from humans and clankers (tq guys)

Artwork by Pucaru

For Rev 1.1 · [Physical checks](FIRST-ARTICLE.md) · [USB protocol](PROTOCOL.md) · [Hardware](../docs/specs.md)

## Try it without a badge

With Python 3.10 or newer, double-click `Run-Studio.cmd` on Windows. On other systems, run `python3 -B preview.py` then `python3 -B serve.py --open` in this folder. Leave the terminal open. No board or account is needed. The launcher builds the local site with the included simulator. To recompile the simulator from C++, see [Rebuild](#rebuild). Serve the preview only, not the repository root.

1. In **Hardware**, select the blue OLED to inspect its pin order, show the empty socket, then flip to the rear. The screen graphic is live and not a stored screenshot. A direct link appends `#hardware/oled` to the preview URL.
2. Edit a profile using demo text. Adjust privacy separately from what the badge itself displays. Check the QR, layout, lion, brightness and timer. Use the artwork editor to convert an image or animated GIF and edit individual frames. Export work before reloading or leaving a shared computer.
3. Try the simulator's four buttons or keyboard, hold BACK for Home and test an exchange using two virtual badges. Rehearse with fictional contacts only. Device prompts in the simulation are not USB approvals. The in-app manual, hardware guide, application guides and 22 developer exercises are available without connecting hardware.
4. For real USB use current desktop Chrome or Edge on loopback or a trusted HTTPS origin, a data cable and an already-running compatible **player**. Close serial monitors. Start at the name tag, click Connect, select the badge and confirm on its screen. Unplug only when saving or updating is finished. Deny any unexpected request. No supported Web Serial? Use the guides, local downloads and simulator instead.

Backups contain personal details including private fields. Keep them outside the site and repository. A profile/art backup does not include contacts, progress, bonds, remote records or event data. Export contacts separately with the owner's consent. Do not use real credentials. Public QR codes are visible to bystanders. Two approvals and a matching code help prevent mistakes; they are not encryption.

## Lion Portal

Open **Applications → Security Lab → Preview the Lion Portal joke** to see the same page embedded in the badge. A direct local preview appends `portal.html` to the server URL. Restart an older preview server after rebuilding so its asset allowlist picks up the new page. In Studio, the simulated badge shows the menu and countdown but cannot create Wi-Fi.

On a real player choose **Security Lab → Lion Portal → OK** to start a one-guest Wi-Fi access point. Join using the fresh name and key on the OLED. The OS may offer a Wi-Fi sign-in window. If not, open `http://192.168.4.1/` while connected. The page has no login, no scripts, no radio pairing, and no external content. Both answers are local page fragments. Press BACK to stop, or let the one-minute session expire. Leave the temporary network afterwards. See [the physical checks](FIRST-ARTICLE.md) before distributing.

## What runs where

- The player uses the shared C++ badge core plus ESP32 drivers. Studio's `simulator.cpp` supplies virtual hardware around the same portable code, compiled to `badge.wasm`. Buttons, screen pixels, menus, profile validation, artwork, games and paired interactions run locally. Desktop Badge Lab covers the private rehearsal separately. The browser build omits hardware drivers, the real puzzle implementation, firmware console and embedded entry point. It does not emulate electrical behavior, real RF/IR, actual USB HID, power, thermal behavior, flash durability or an organiser backend.
- `web/device.js` hosts the web core, `web/serial.js` handles S2 and codecs, `web/studio.js` owns navigation, editing and transfers, `web/edit.js` edits page-format artwork. The manuals and independent lesson patches are in `web/guide.js` and `web/lessons.js`. No external service or API key is needed for the built site. External references open separately. The worker caches only the static application on supported published origins. Loopback previews skip automatic worker registration to avoid stale local rebuilds.
- Installer scope: already-running S2 player only. Select a known-good application-only image and obtain its SHA-256 from an **independent trusted channel**. The host checks the digest; the device checks target and transfer integrity before changing the next boot slot. This is not authenticated boot or automatic rollback. No device firmware images are bundled. Blank boards and broken applications need [bench recovery](FIRST-ARTICLE.md).
- Player persistence migrates schema 1 to schema 2 on the next save. Export before conversion; older players cannot reliably load new saves. The profile wire schema and the on-disk schema are distinct. Radio data v2 requires matched peers. Keep old organiser/release assets separate. Do not distribute a mixed fleet.

## Rebuild

Run from `studio` in a local clone containing the adjacent `firmware` sources. Use Python 3, Node 24 and [WASI SDK 35](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-35). Set `WASI_SDK_PATH` to the unpacked SDK directory containing `bin`, not to the compiler executable. No front-end installation or framework build is needed.

```powershell
$env:WASI_SDK_PATH = 'C:\tools\wasi-sdk-35'
python -B build.py
node test.mjs
python -B check_output.py
python -B serve.py --open
```

The example SDK path is a placeholder. The full build compiles the web core and copies an explicit 16-file public list into ignored `dist`. Only use `--pages-only` for static edits when the local WASM is known current. A `--wasm-only` change still needs a bundle rebuild to refresh the cache version. After changing the core, copy the rebuilt `dist/badge.wasm` to `badge.wasm` before sharing the preview. A failing check is a stop, not permission to serve extra files. Do not add raw Gerbers, photos, event files, application images, attendee data or diagnostics to the public directory.

### Verification from the repository root

For the whole matrix also install PlatformIO Core, a native C++17 compiler (tested with MinGW), Git, Python with Pillow and `zxing-cpp`, and a writable temporary directory. The checks below **do not upload to a badge**. The compilation database is temporary and may include local paths; preserve any pre-existing copy. PlatformIO downloads its board toolchains on first run.

```powershell
Push-Location firmware
pio run -e badge -e devkit -e sim -e beacon -e lamp -e ranger -j 4
python tools/native.py
python tools/native.py --sim
python test/rehearsal.py
python sim/lab.py --check
python test/lifecycle_windows.py  # Windows desktop simulator only
pio run -e badge -t compiledb -j 2
Pop-Location
python -B studio/check_lessons.py
$frames = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
node studio/test.mjs $frames.FullName
python -B studio/check_output.py --images --qr $frames.FullName
```

Browser automation is developer-only. Provide `playwright-core@1.56.1` and `axe-core@4.10.3` in a disposable Node workspace and point `NODE_PATH` at its `node_modules`. Start the loopback server in a separate window. Set `BADGE_TEST_URL` to its printed `http://127.0.0.1:PORT/` URL. Run `node studio/browser.cjs $browser $captures` with the full path to an installed desktop Chromium executable and a separate output directory, once for Chrome and once for Edge. This uses a synthetic serial fixture, **not** a device. Use [the physical checklist](FIRST-ARTICLE.md) separately.

## Artwork and mechanical basis

The production reference is the submitted Rev 1.1 COLOUR job, matching BOM, colour CPL, schematic and the two matching JLCPCB PCBA viewer captures. See the [manufacturing set](../manufacturing/). Only if rebuilding these layers, run `python board.py GERBERS.zip BOM.csv CPL.csv PCBA_FRONT.png PCBA_REAR.png` from this directory with the **corresponding exact inputs** in that order. Pillow with WebP support is required. This replaces the two render layers and is tied to the panel breaks of this job. For the same job, use the supplied built layers as-is. The proprietary colour data were not decoded. Drawn component bodies are illustrations and the viewer is not a calibrated colour proof. Nothing here modifies the PCB.

The blue OLED is original vector artwork over the socket, with a live 128 × 64 display. [LCDWiki mechanical drawing](https://www.lcdwiki.com/images/d/d5/1.3OLED_Size.png) and [module family](https://www.lcdwiki.com/1.3inch_IIC_OLED_Module_SKU:MC130VX) inform its approximate envelope only. The reference supply order is different: **use the actual VDD, GND, SCK, SDA photo and J3 nets**. The controller, dimensions and vertical clearances require a sample. See the first-board checks before power.

Design research, not bundled dependencies: [Badger](https://badger.github.io/), [Badgerpress](https://github.com/badger/badgerpress), [Wootility](https://wootility.io/), [34B](https://34b.ninja/), [DEF CON badge reference](https://defcon.nsakek.com/), [Web Serial badge write-up](https://pixel.curious.supplies/blog/webserial/), [Badge.team](https://badge.team/), [JSConf badge firmware](https://github.com/ElectronicCats/jscon-2026-firmware). Keep author credits and existing notices, including Project Nayuki QR (MIT), Inter (SIL OFL 1.1) and NimBLE-Arduino (Apache 2.0 for the device). Verify rights to project code, illustration, fonts and rendered views before any distribution.
