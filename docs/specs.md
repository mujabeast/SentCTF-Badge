# SentCTF Badge V1 Specification

## Features

- ESP32-S3 processor
- USB-C programming and charging
- Rechargeable 1-cell LiPo battery
- Operates while charging
- OLED display
- Addressable RGB LEDs
- Infrared profile exchange between badges
- Navigation buttons
- Wi-Fi and Bluetooth available for future features

## Power architecture

USB-C / LiPo
-> BQ24074 PowerPath charger
-> VSYS
-> 3.3 V buck-boost regulator
-> ESP32 and peripherals

## Main components

| Function | Exact component | Selection |
|---|---|---|
| Processor | ESP32-S3-WROOM-1-N8 | Current |
| USB-C connector | HRO TYPE-C-31-M-12 | Current |
| USB ESD protection | ST USBLC6-2SC6 | Current |
| LiPo charger | TI BQ24074RGT | Current |
| 3.3 V regulator | TI TPS63031 | Not confirmed |
| OLED | Winstar WEA012864D-03, SSD1306, 128x64, I2C | Not confirmed |
| RGB LEDs | Worldsemi WS2812B-MINI-V6 | Not confirmed |
| IR transmitter | Vishay TSAL6200 | Not confirmed |
| IR receiver | Vishay TSOP38238 | Not confirmed |
| IR LED driver | AO3400A N-channel MOSFET | Not confirmed |
| Battery thermistor | SEMITEC 103AT-2, 10 kohm | Not confirmed |
| Battery connector | JST S2B-PH-K-S, 2-pin | Not confirmed |
| Battery | Protected 1S 3.7 V LiPo | Capacity TBD |
| Buttons | TBD | Not selected |
| Power switch | TBD | Not selected |

## Current component values

### ESP32 support circuit

| Component | Value |
|---|---:|
| EN pull-up | 10 kohm |
| EN capacitor | 1 uF |
| GPIO0 pull-up | 10 kohm |
| ESP32 bulk capacitor | 22 uF |
| ESP32 decoupling capacitor | 100 nF |

### USB-C circuit

| Component | Value |
|---|---:|
| CC1 resistor | 5.1 kohm |
| CC2 resistor | 5.1 kohm |
| USB D+ series resistor | 22 ohm |
| USB D- series resistor | 22 ohm |

### BQ24074 charger

| Component | Value | Function |
|---|---:|---|
| C4 | 1 uF | USB input capacitor |
| C5 | 10 uF | Battery capacitor |
| C6 | 10 uF | System-output capacitor |
| R7 | 3.6 kohm, 1% | Approximately 247 mA charging |
| R8 | 3.24 kohm, 1% | Approximately 497 mA USB limit |
| R9 | 3.0 kohm, 1% | Approximately 25 mA termination |
| R10 | 49.9 kohm, 1% | Approximately 6.65-hour timer |

## Current GPIO connections

| Function | GPIO |
|---|---:|
| USB D- | GPIO19 |
| USB D+ | GPIO20 |
| BOOT | GPIO0 |
| OLED SDA | TBD |
| OLED SCL | TBD |
| RGB LEDs | TBD |
| IR transmitter | TBD |
| IR receiver | TBD |
| Buttons | TBD |

## Datasheets

- [ESP32-S3-WROOM-1](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf)
- [ESP32-S3 hardware design guide](https://www.espressif.com/sites/default/files/documentation/esp32-s3_hardware_design_guidelines_en.pdf)
- [HRO TYPE-C-31-M-12](https://wmsc.lcsc.com/wmsc/upload/file/pdf/v2/lcsc/2410010003_Korean-Hroparts-Elec-TYPE-C-31-M-12_C165948.pdf)
- [USBLC6-2SC6](https://www.st.com/resource/en/datasheet/usblc6-2.pdf)
- [BQ24074](https://www.ti.com/lit/ds/symlink/bq24074.pdf)
- [BQ24074 configuration guide](https://www.ti.com/lit/an/slua947a/slua947a.pdf)
- [TPS63031](https://www.ti.com/lit/ds/symlink/tps63030.pdf)
- [Winstar OLED module](https://www.winstar.com.tw/products/oled-module/graphic-oled-display/4-pin-oled.html)
- [WS2812B-MINI-V6](https://www.world-semi.com/downloads/datasheets/en/ws2812b-mini-v6-1.0.pdf)
- [TSAL6200 IR transmitter](https://www.vishay.com/docs/81010/tsal6200.pdf)
- [TSOP38238 IR receiver](https://www.vishay.com/docs/82491/tsop382.pdf)
- [AO3400A MOSFET](https://www.aosmd.com/sites/default/files/res/datasheets/AO3400A.pdf)
- [SEMITEC 103AT-2 thermistor](https://www.semitec-global.com/products/thermistor_at/)
- [JST S2B-PH-K-S connector](https://www.jst-mfg.com/product/index.php?search_product=S2B-PH-K-S&type=1)

## Still to decide

- Battery capacity and physical dimensions
- Number of RGB LEDs
- Final OLED size and colour
- Exact buttons
- Exact power switch
- Whether TPS63031 supplies enough current
- Final GPIO allocation
- PCB assembly method