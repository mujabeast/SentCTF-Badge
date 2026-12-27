# SentCTF Badge

Making my first hardware badge for my club that i love very much.

<p align="center">
  <img src="artwork/front.webp" width="42%" alt="Front of the lion with the OLED socket, IR eyes and D-pad">
  <img src="artwork/back.webp" width="42%" alt="Back of the lion with the battery area and ESP32-S3">
</p>

I made this little lion for NTU Sentinels’ SentCTF. It’s a name tag you can play games on, swap contact cards with and reprogram after the event.

**[Try Badge Studio](studio/#try-it-without-a-badge) · [Firmware](firmware/) · [Hardware](docs/specs.md) · [Manufacturing files](manufacturing/)**

## What can it do?

- Show your name, a QR code or a little lion companion.
- Swap cards with another badge when both people confirm the same code.
- Play eight games, including Snake and IR Duel, and try ten practice challenges.
- Learn infrared commands, control your media and explore the Security Lab.
- Draw your own OLED artwork or turn a GIF into an animation.

## Badge Studio

![Badge Studio showing the plug-in OLED and its pin order](artwork/studio.png)

No board yet? Download and extract the project. On Windows with Python 3.10 or newer, double-click [Run Studio](studio/Run-Studio.cmd) in the Studio folder. Try two virtual badges and press **DOWN** on both to swap cards. The [Studio guide](studio/) covers setup on other systems too.

## Hardware

| Part | Rev 1.1 |
| --- | --- |
| Controller | ESP32-S3-WROOM-1-N8 |
| Screen | 1.3-inch, 128 × 64 monochrome OLED |
| Connections | Wi-Fi, BLE, ESP-NOW, infrared, Qwiic and UART |
| Controls and lights | Four buttons and three RGB LEDs |
| Power | Rechargeable single-cell LiPo, USB-C charging |

The pictures show assembly previews without the plug-in OLED. The [KiCad designs](hardware/) are earlier versions. The [Rev 1.1 schematic](manufacturing/SentCTF-Badge-schematic.pdf) matches the order.

## Status

- [x] Board design, routing and artwork
- [x] Rev 1.1 submitted for manufacturing
- [x] Firmware and Badge Studio working in simulation
- [ ] [Test the physical boards](studio/FIRST-ARTICLE.md)

## Credits

Hardware designed by Mujabeast with lots n lots of help from humans and clankers (tq guys)

Artwork by Pucaru

Made for NTU Sentinels.
