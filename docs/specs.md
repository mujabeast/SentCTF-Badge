# SentCTF Badge hardware

**Rev 1.1 is the board ordered from JLCPCB.** See the [schematic](../manufacturing/SentCTF-Badge-schematic.pdf), [front](../manufacturing/assembly-front.pdf) and [back](../manufacturing/assembly-back.pdf) assembly drawings. The [KiCad projects](../hardware/) are earlier designs, not editable sources for this order.

## Connections

| Part | Connection |
| --- | --- |
| ESP32-S3-WROOM-1-N8 | 8 MB flash; BOOT on GPIO 0, RESET on EN |
| D-pad (active low) | OK 1, BACK 2, UP 6, DOWN 10 |
| Infrared eyes | D5 transmit 4, U6 receive 5 |
| Three WS2812B-MINI-V6 LEDs | GPIO 7, GRB, D2 → D3 → D4 |
| I²C | SDA 8, SCL 9. OLED at 0x3C, MAX17048 at 0x36, Qwiic on J4 |
| USB-C | D− 19, D+ 20 |
| J5 debug UART | 3.3 V logic, TX 43, RX 44 |

The lion is about 100 × 105 mm without the assembly rails. The order uses a two-layer board with a white solder mask and colour artwork.

## Before powering the badge

**J3 is the socket, not the OLED.** With the screen facing you and pins at the top, check for **VDD (3.3 V), GND, SCK, SDA** from left to right. SCK means SCL here. Some 1.3-inch modules reverse the supply pins. Check markings, continuity and fit with all power disconnected. Do not try a mismatched module. The 128 × 64 player defaults to SH1106; SSD1306 is selectable. Confirm the actual display controller on the board.

Use a protected single-cell LiPo and check J2 polarity with a meter (pin 1 positive). The BQ24074 power path feeds the switched rail and AP7361C-33 regulator. SW3 does **not** disconnect the battery or stop charging. Rev 1.1 adds Q3 for reverse-polarity protection and uses a fixed R20, not a battery temperature sensor. Never charge unattended or while wearing the badge.

## Ordering files

Keep the [colour Gerbers](../manufacturing/SentCTF-Badge-Gerbers-COLOUR.zip), [BOM](../manufacturing/SentCTF-Badge-JLCPCB-BOM.csv) and [colour placement file](../manufacturing/SentCTF-Badge-JLCPCB-CPL-COLOUR.csv) together. The BOM and placements agree on 63 fitted parts: 18 front and 45 back. Do not mix these files with a different panel origin. Physical testing is still pending.

**D5 changed after the order was submitted.** The BOM now uses Everlight IR15-21C/TR8 (LCSC C22357565) instead of IR26-21C/L110/TR8 (C73929). The original is a reverse-mount LED and needs a hole this PCB does not have. The Gerbers and placement file are unchanged. The schematic PDF still shows the old part number.

Align D5 by polarity, not pin number: from the front, **cathode (−) left, anode (+) right**. The new LED has a wider, less focused beam, so infrared range may be shorter and still needs testing.
