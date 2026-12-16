# SentCTF Badge Production Review

This folder contains the minimum set of files needed to review the current
production candidate.

## Authoritative files

- `SentCTF-Badge-colour.eprj2`: current EasyEDA Pro PCB layout and colour artwork.
- `SentCTF-Badge-production.kicad_sch`: electrical schematic reference only.
- `SentCTF-Badge-Gerbers.zip`: exact fabrication layers intended for JLCPCB.
- `SentCTF-Badge-JLCPCB-BOM.csv`: exact assembly BOM with LCSC part numbers.
- `SentCTF-Badge-PickAndPlace.xlsx`: assembly coordinates and rotations.
- `SentCTF-Badge-handoff-summary.md`: design history, known limitations, order
  settings, and remaining checks.

The EasyEDA project is the current production PCB. Do not generate replacement
Gerbers from the KiCad schematic or from an older KiCad PCB.

## Suggested review order

1. Read `SentCTF-Badge-handoff-summary.md`.
2. Check the circuit in `SentCTF-Badge-production.kicad_sch`.
3. Check the physical PCB and artwork in `SentCTF-Badge-colour.eprj2`.
4. Inspect `SentCTF-Badge-Gerbers.zip` in a Gerber viewer.
5. Cross-check the BOM and pick-and-place file against the PCB.

## Critical checks

- Battery connector polarity and connector compatibility.
- Power, charging, 3.3 V regulation, and BQ24074 TS configuration.
- ESP32-S3 strapping pins and antenna keep-out.
- USB-C, USB ESD protection, and D+/D- routing.
- Orientation of all polarised parts.
- OLED pin order and physical fit.
- Component placement, rotations, board outline, panel tabs, and artwork alignment.
- In the JLCPCB placement preview, inspect J2 carefully and confirm D5, R1, R2,
  and TH1.

## JLCPCB upload files

Upload exactly these three files:

1. `SentCTF-Badge-Gerbers.zip`
2. `SentCTF-Badge-JLCPCB-BOM.csv`
3. `SentCTF-Badge-PickAndPlace.xlsx`

The pick-and-place file contains mechanical and non-fitted rows that are not in
the BOM. JLCPCB should assemble only the 62 parts present in the BOM.
