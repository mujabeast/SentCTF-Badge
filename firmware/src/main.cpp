#include "hal/board.h"
#include <Arduino.h>

namespace {
sent::Board hardware;
sent::Badge app(hardware);
}

void setup() {
    hardware.begin(app);
}

void loop() {
    hardware.poll(app);
}
