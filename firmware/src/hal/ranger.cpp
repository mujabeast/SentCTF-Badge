// Standalone event token. For a separate, USB-powered ESP32-S3 DevKit only.
// SDA <-> GPIO8, SCL <-> GPIO9, GND <-> GND; leave the Qwiic 3V3 wire disconnected.
#include "pins.h"
#include "core/types.h"
#include <Arduino.h>
#include <Wire.h>

namespace {
volatile uint32_t visits = 0;
void sendMarker() {
    Wire.write(sent::stationBytes, sizeof(sent::stationBytes));
    ++visits;
}
}

void setup() {
    Serial.begin(115200);
    Wire.onRequest(sendMarker);
    const bool ready = Wire.begin(uint8_t(pins::token), pins::sda, pins::scl, 400000u);
    if (!ready) {
        while (true) {
            Serial.println("ERROR: I2C key not available.");
            delay(1500);
        }
    }
}

void loop() {
    static uint32_t shown = UINT32_MAX;
    if (Serial && shown != visits) {
        shown = visits;
        Serial.printf("Ranger Key ready / 0x%02x / %lu reads\n", pins::token, (unsigned long)shown);
    }
    delay(100);
}
