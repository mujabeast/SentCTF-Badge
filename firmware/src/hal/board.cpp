#include "board.h"
#include <Arduino.h>
#include <Wire.h>
#include <USB.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include <esp_system.h>
#include <LittleFS.h>
#include <sys/time.h>

namespace sent {
namespace {
uint8_t readButtons() {
    uint8_t value = 0;
    for (int i = 0; i < 4; ++i) {
        if (!digitalRead(pins::keys[i])) value |= 1u << i;
    }
    return value;
}

bool ack(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission(true) == 0;
}

bool oledWrite(uint8_t addr, uint8_t cmd, const uint8_t* data, size_t count) {
    Wire.beginTransmission(addr);
    if (Wire.write(cmd) != 1 || Wire.write(data, count) != count) {
        Wire.endTransmission(true);
        return false;
    }
    return Wire.endTransmission(true) == 0;
}
}

void Board::busInit() {
    Wire.setBufferSize(192);
    if (!Wire.begin(pins::sda, pins::scl, 400000u)) return;
    Wire.setTimeOut(18);
    displayInit();
    battery();
}

void Board::displayInit() {
    const int addr = ack(0x3c) ? 0x3c : ack(0x3d) ? 0x3d : 0;
    hw.oledAddress = addr;
    hw.oled = false;
    if (!addr) return;
    const uint8_t setup[] = {
        0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0, 0x40,
        0xa1, 0xc8, 0xda, 0x12, 0x81, 0x5a, 0xd9, 0x22,
        0xdb, 0x35, 0xa4, 0xa6
    };
    const uint8_t sh[] = {0xad, 0x8b, 0x32, 0xaf};
    const uint8_t ss[] = {0x8d, 0x14, 0x20, 0x02, 0xaf};
    if (!oledWrite(addr, 0, setup, sizeof(setup))) return;
    hw.oled = shPanel ? oledWrite(addr, 0, sh, sizeof(sh)) : oledWrite(addr, 0, ss, sizeof(ss));
    contrast = 0x5a;
    wholeScreen = true;
}

void Board::show(const Screen& frame, uint8_t brightness) {
    uint8_t addr = hw.oledAddress;
    if (!hw.oled) return;
    if (contrast != brightness) {
        const uint8_t change[] = {0x81, brightness};
        if (oledWrite(addr, 0, change, sizeof(change))) contrast = brightness;
    }
    for (int row = 0; row < 8; ++row) {
        const int offset = row * 128;
        if (!wholeScreen && !memcmp(cached + offset, frame.data + offset, 128)) continue;
        // SH1106 exposes 132 columns; 128-pixel modules normally start at RAM column 2.
        const uint8_t move[] = {uint8_t(0xb0 | row), uint8_t(shPanel ? 2 : 0), 0x10};
        if (!oledWrite(addr, 0, move, sizeof(move)) || !oledWrite(addr, 0x40, frame.data + offset, 128)) {
            hw.oled = false;
            nextRetry = millis() + 1800;
            return;
        }
        memcpy(cached + offset, frame.data + offset, 128);
    }
    wholeScreen = false;
}

void Board::inventory() {
    hw.token = false;
    hw.devices = 0;
    memset(hw.bus, 0, sizeof(hw.bus));
    for (int addr = 8; addr <= 119; ++addr) {
        if (ack(uint8_t(addr))) {
            hw.bus[addr / 8] |= 1u << (addr % 8);
            ++hw.devices;
        }
        if (!(addr % 16)) delay(1);
    }
    if (!(hw.bus[pins::token / 8] & (1u << (pins::token % 8)))) return;
    constexpr int n = sizeof(stationBytes);
    if (int(Wire.requestFrom(pins::token, n)) != n) return;
    uint8_t proof[n];
    for (int i = 0; i < n; ++i) proof[i] = Wire.read();
    hw.token = memcmp(proof, stationBytes, n) == 0;
}

void Board::battery() {
#ifdef SENT_WOKWI
    hw.millivolts = 3860;
    hw.percent = 72;
#else
    hw.millivolts = hw.percent = -1;
    // MAX17048: VCELL followed by SOC. Read only; don't disturb the learned state.
    Wire.beginTransmission(uint8_t(pins::gauge));
    Wire.write(uint8_t(0x02));
    if (Wire.endTransmission(false) || Wire.requestFrom(pins::gauge, 4) != 4) return;
    const uint32_t high = Wire.read();
    const uint32_t low = Wire.read();
    const uint32_t soc = Wire.read();
    const uint32_t fraction = Wire.read();
    const int mv = int((((high << 8) | low) * 5u + 32u) / 64u);
    if (mv < 2200 || mv > 4550 || soc > 110) return;
    hw.millivolts = mv;
    hw.percent = std::min(100, int(soc + (fraction >= 128)));
#endif
}

void Board::begin(Badge& app) {
    Serial.setRxBufferSize(768);
#if ARDUINO_USB_MODE
    Serial.setTxBufferSize(2048);
#endif
    initHid();
    Serial.begin(115200);
    Serial.setTxTimeoutMs(125);
    Serial0.begin(115200, SERIAL_8N1, pins::uartRx, pins::uartTx);
    bool resumed = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT1;
    if (resumed) rtc_gpio_deinit(gpio_num_t(pins::irOut));
    for (int pin : pins::keys) {
        if (resumed) rtc_gpio_deinit(gpio_num_t(pin));
        pinMode(pin, INPUT_PULLUP);
    }
    delay(25);
    const uint8_t held = readButtons();
    keys.reset(held);
    uint8_t mac[6]{};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(hw.mac, sizeof(hw.mac), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    initTiming();
    busInit();
    mount();
    bool beacon = false;
#ifdef SENT_BEACON
    beacon = true;
#endif
    const bool test = !resumed && (held & (1u << Ok));
    app.begin(millis(), esp_random(), crc32(mac, sizeof(mac)), test, beacon);
    if (!resumed && (held & 3u)==3u) app.recoverPanel();
    nextBattery = millis() + 2000;
    nextRetry = millis() + 1800;
    if (resumed && !beacon) app.key(Home, millis());
#ifdef SENT_LAMP
    if (!test) app.lampBoot(millis());
#endif
}

void Board::poll(Badge& app) {
    uint32_t ms = millis();
    const auto buttons = readButtons();
    pollHid();
    if (app.current() == Extras && (buttons & (1 << Back))) app.toolsLab().interrupt();
    const Key pressed = keys.poll(buttons, ms, app.repeat(), app.current() == Extras);
    if (pressed != None && (!(buttons & (1 << Back)) || pressed==Home || app.current()!=Extras))
        app.key(pressed, ms);
    pollSerial(app);
    pollLight(app);
    pollRadio(app);
    if (app.current()==Extras && !digitalRead(pins::keys[Back])) app.toolsLab().interrupt();
    ms = millis();
    const auto panel=app.data().profile.panel;
    const bool desired=panel ? panel==2 : pins::sh1106;
    if (desired!=shPanel) {
        shPanel=desired;
        displayInit();
    }
    if (!hw.oled && due(ms, nextRetry)) {
        displayInit();
        nextRetry = ms + 2500;
    }
    if (due(ms, nextBattery)) {
        battery();
        nextBattery = ms + 4000;
    }
#if ARDUINO_USB_MODE
    hw.usb = HWCDC::isPlugged();
#else
    hw.usb = bool(USB);
#endif
    hw.freeHeap = ESP.getFreeHeap();
    hw.minHeap = ESP.getMinFreeHeap();
    if (!Serial && app.studioActive()) app.studioClose();
    app.tick(millis());
    ms = millis();
    if (app.needsDraw() || due(ms, nextScreen)) {
        show(app.render(), app.contrast());
        nextScreen = ms + (app.current() == Playing ? 32u : app.current() == MyQr ? 500u : app.screenPeriod());
    }
    if (due(ms, nextRefresh)) {
        uint32_t rgb[3];
        app.leds(rgb);
        lights(rgb);
        nextRefresh = ms + 32;
    }
    delay(1);
}

void Board::sleep() {
    uint32_t off[3]{};
    lights(off);
    const uint8_t blank[] = {0xae};
    if (hw.oled) oledWrite(hw.oledAddress, 0, blank, sizeof(blank));
    while (readButtons()) delay(15);
    delay(30);
    uint64_t mask = 0;
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    for (int key : pins::keys) {
        const gpio_num_t pin = gpio_num_t(key);
        rtc_gpio_init(pin);
        rtc_gpio_set_direction(pin, RTC_GPIO_MODE_INPUT_ONLY);
        rtc_gpio_pulldown_dis(pin);
        rtc_gpio_pullup_en(pin);
        mask |= 1ULL << key;
    }
    if (esp_sleep_enable_ext1_wakeup(mask, ESP_EXT1_WAKEUP_ANY_LOW) != ESP_OK) ESP.restart();
    if (hw.disk) LittleFS.end();
    // Keep the transistor off while the CPU and RMT hardware sleep.
    rtc_gpio_init(gpio_num_t(pins::irOut));
    rtc_gpio_set_direction(gpio_num_t(pins::irOut), RTC_GPIO_MODE_OUTPUT_ONLY);
    rtc_gpio_set_level(gpio_num_t(pins::irOut), 0);
    esp_deep_sleep_start();
}

void Board::timeSet(uint32_t epoch) {
    timeval tv{time_t(epoch), 0};
    settimeofday(&tv, nullptr);
}
uint32_t Board::timeGet() { return uint32_t(time(nullptr)); }
}  // namespace sent
