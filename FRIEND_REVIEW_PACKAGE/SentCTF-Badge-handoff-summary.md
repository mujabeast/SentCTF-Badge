# SentCTF Badge — handoff summary (as of 17 Dec 2026, ~02:00 UTC+8)

## Background
- The badge was designed and verified in **KiCad 10** (ERC 0, DRC 0, schematic/PCB parity 0). Source and reference outputs, all **unchanged**:
  - `~/Sentinels/SentCTF-Badge/hardware/production/SentCTF-Badge-production.kicad_sch`
  - `~/Sentinels/SentCTF-Badge/hardware/production/SentCTF-Badge-production.kicad_pcb`
  - `~/Sentinels/SentCTF-Badge/manufacturing/production/` (KiCad Gerbers, BOM, CPL, assembly PDFs, final-report.md)
- To get **JLCPCB full-colour silkscreen**, the KiCad PCB was imported into **EasyEDA Pro 4.1.128**:
  - Project: `~/Documents/EasyEDA-Pro/projects/SentCTF-Badge-colour.eprj2`
  - The real board is the PCB document **"SentCTF-Badge-production"**. It is **PCB-only, with no EasyEDA schematic**; the KiCad schematic is the circuit reference.
  - A stray **Board1 / Schematic1 / PCB1** was created on 16 Dec at 20:49. It is unrelated and probably empty. **Never export from PCB1.**
  - Colour artwork is embedded on Top Silkscreen. "Use JLC color silkscreen" is enabled, and the board base colour is white on both sides.
- **The EasyEDA board now differs from the KiCad PCB** because of the fixes below. EasyEDA and its exports are the production source. Do **not** re-import from KiCad, because that would bring back the importer bugs.

## Problems found in the KiCad → EasyEDA import, and fixes done in EasyEDA
Coordinates are in mm. EasyEDA editor Y is negative, so the editor shows Y = −(KiCad Y).
1. **SW3 power-switch peg holes were lost** by the importer, leaving GND copper in their place. Restored as two **Ø0.85 mm Slot Regions (NPTH)** at editor (147.243, −99.238) and (146.517, −102.148). Locked.
2. **Bottom paste had been changed to 100% on the exposed pads.** Set Paste Mask Expansion to −5 mm (custom) on the large centre pads of **U1.41, U3.17 and U5.9**, restoring the original segmented windows at 47.9%, 60.6% and 61.7%. Paste also removed from **TP1–TP8 and JP1**.
3. **U1’s 12 thermal via-pads:** land enlarged from 0.6 to **0.8 mm** (0.3 mm hole, 0.25 mm ring). **Top solder mask expansion −1 mm** to tent the front; bottom left at 0.
4. **GND vias moved off capacitor pads:** C5 via (72.5, 110.5) → (72.5, 109.75); C9 via (65.5, 86) → (66.45, 86), in KiCad Y-down coordinates.
5. **Copper-to-board-edge:** the importer re-poured GND at 0.254 mm from the edge, while KiCad used 0.5 mm. Design Rules → Safe Spacing: **Board Outline ↔ Copper/Plane Zone = 0.5 mm**. Pours rebuilt; copper is now about 0.50 mm from the edge.
6. **UART_RX track** near the lower SW3 hole re-routed slightly. The DRC hole-clearance error is gone; the gap is now 0.342 mm.
7. **Layer stack** had imported about 39× too thin (0.04 mm total). Fixed to mask 0.01, copper 0.035, core about 1.51, **total 1.6 mm**.
8. **Panel** (Tools → Panelize): Stamp Hole, **All Objects** (required for colour silkscreen), 1 × 1, column/row spacing 1.6 mm, stamp holes Ø0.55 at 0.85 mm pitch with 8 holes per tab, **Stamp Hole Group column 1, row 2**, meaning **2 tabs per rail**. **8 mm rails top and bottom**, Ø2 tooling holes, Ø1 fiducials with 0.5 mm mask expansion. Panel size 100 × 124.2 mm.
   - The bottom tabs sit beside the ESP32, about 4.4 mm from the module, instead of under its antenna end.
   - **Known concern:** with 2 tabs per rail, the strip between the two tabs is a closed outline, and **JLCPCB’s Gerber viewer renders it as solid board**. It is meant to be routed out. The user chose to keep this layout and ask JLCPCB to confirm.
- **Remaining DRC items, all accepted as intentional:** 3 × Panel Interference (antenna keep-out regions e0/e1 and U1’s keep-out extending past the outline) and 2 × JP1 Fill-Region-to-pad (JP1 is an intentional net-tie bridge joining Net-(JP1-A) to /QWIIC_3V3 through the F1 fuse output).

## Final order files
- **Gerber:** `Gerber_SentCTF-Badge-production_2026-12-16.zip`, the latest EasyEDA export from 16 Dec at 23:36, with 2 tabs per rail and 8 mm rails. Usually in Downloads.
- **Pick and Place:** `PickAndPlace_SentCTF_Badge_production_2026_12_16.xlsx`, the latest export with 75 rows. JLCPCB ignores the 13 that are not in the BOM: H1, H2, TP1–8, JP1, J5 and BAT_MECH.
- **BOM to upload:** `~/Documents/Vector/2026-12-16_01-31-10/SentCTF-Badge-JLCPCB-BOM.csv`. Generated from the verified KiCad BOM: 38 lines and 62 fitted parts, each with its exact JLCPCB part number. Columns are Comment, Designator, Footprint and JLCPCB Part #. EasyEDA’s own BOM export had no LCSC numbers, so do not use it.

## Verification of the final Gerber and CPL
- All **72 named nets** are intact, with no unintended shorts or opens. The only joined pair is the intentional JP1 tie. No stray copper islands.
- Top tab stamp-hole rim to copper: **0.31 mm**, previously 0.073. Bottom tabs: **about 4.4 mm** from the ESP32 module body. Fiducials **4.0 mm** from the panel edge. No copper in the antenna area.
- SW3 holes present. Segmented paste on U1, U3 and U5. No paste on test points or JP1. U1 front thermal holes tented.
- The CPL is unchanged from the previous export: 62 fitted parts, **18 top and 44 bottom**.
- All 38 LCSC codes were checked against public JLCPCB listings: 23 Basic and 15 Extended part types, all showing stock. JLCPCB’s BOM matcher matched all 38 to the exact intended codes.

## JLCPCB order settings
- **PCB:** FR-4, 2 layers, 100 × 125 mm, **Panel Qty 5**, Panel by Customer **1 × 1**, **1.6 mm**, **White**, black silkscreen, TG135, **ENIG 1U**, 1 oz, tented vias, minimum via 0.3/(0.4/0.45), ±0.2 outline, **Confirm Production file = Yes**, Remove Mark, flying probe, **EasyEDA multi-color silkscreen**, X-out Not Accept.
- **PCB Remark:** "Panel by customer, 1 board per panel. The two small enclosed areas between the stamp-hole tabs (top and bottom, between the rails and the board) are cut-outs — please rout them out. The board should only be attached to the rails by the four stamp-hole tabs."
- **PCBA:** Standard, **Both Sides**, quantity 5, **Edge rails/fiducials Added by Customer**, **Confirm Parts Placement = Yes**, parts selected by customer, high-temperature paste. Depanel is optional. Stencil toggle off. **Baking for the WS2812B-MINI-V6 (D2–D4, MSL 5) confirmed** at about $7.94.
- **Product description:** Research/Education/DIY → Development Board (HS 847330). Price was about $210 before the final additions.

## Open items and known risks
1. In JLCPCB’s placement preview, **J2 (JST-PH battery socket) is rotated 180°**: JLC’s model opening faces U5. **Rotate J2 by 180°** so the opening faces the ear/top and the two small leads sit on pads 1 and 2 near the “+”. J4, SW3 and J3 looked correct. J3 is a symmetric SMD female header whose holes are in the plastic top. Also check J1, U1 and polarised parts.
2. In the BOM match, **tick D5** (IR LED; JLC flags it as “difficult processing” and may add a fee) and **tick R1/R2/TH1** (C25804; TH1 is intentionally a fixed 10k resistor).
3. Get JLCPCB to confirm the enclosed tab areas are routed out, and check this in the production-file confirmation.
4. **Design risks to remember:** no battery temperature sensing (TH1 is a fixed 10 kΩ on BQ24074 TS), so use only a protected 1S LiPo, check J2 polarity with a meter and do not charge unattended. Vias remain in some pads (U3/U4 thermal pads, J3.4, J4.3, C4, C6), which is accepted practice. The USB pair is not impedance-controlled (about 110 Ω estimate; full-speed USB only).
5. Plan a small pilot: test power, USB, programming, charging, buttons, IR, RGB and OLED before a larger run.

## Reports
- `~/Documents/Vector/SentCTF-Badge-colour-preorder-audit.md`: 14 Dec audit of the original EasyEDA import. Historical; most issues are now fixed.
- `~/Documents/Vector/SentCTF-Badge-2026-12-16-release-audit.md`: 16 Dec audit before the panel, copper-edge, UART and stack fixes. Some blockers listed there have since been resolved, as described above.
