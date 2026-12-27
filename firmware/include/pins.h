#pragma once
#include <stdint.h>

// SentCTF R1: keep hardware assumptions out of all game and menu code.
namespace pins {
constexpr uint8_t keys[] = {6, 10, 2, 1};  // SW6, SW7, SW5, SW4. Pull up; pressed = 0.
constexpr int pixels = 7;                  // D2 -> D3 -> D4, GRB
constexpr int irOut = 4, irIn = 5;         // Q1 -> D5, U6 active low
constexpr int sda = 8, scl = 9;            // OLED J3, MAX17048, Qwiic J4
constexpr int uartTx = 43, uartRx = 44;    // J5 UART0 (3.3 V only)
constexpr int usbDm = 19, usbDp = 20;      // Native USB Serial/JTAG
constexpr int gauge = 0x36;
constexpr int token = 0x42;                // Optional organiser Qwiic station
constexpr int eventChannel = 6;
#if defined(SENT_WOKWI) || defined(SENT_SSD1306)
constexpr bool sh1106 = false;
#else
constexpr bool sh1106 = true;
#endif
}  // namespace pins
