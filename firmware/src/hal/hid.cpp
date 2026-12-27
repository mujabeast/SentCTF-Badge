#include "board.h"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <atomic>
#include <memory>
#if !ARDUINO_USB_MODE
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <USBHIDConsumerControl.h>
#endif

namespace sent {
namespace {
#if !ARDUINO_USB_MODE
// Register both interfaces before the Arduino core starts USB CDC.
USBHIDKeyboard keyboard;
USBHIDConsumerControl consumer;
USBHID usb;
#endif
// HOGP reports: boot layout keyboard, three-button relative mouse + wheel, consumer.
uint8_t descriptor[] = {
  0x05,1,0x09,6,0xa1,1,0x85,1,0x05,7,0x19,0xe0,0x29,0xe7,0x15,0,0x25,1,
  0x75,1,0x95,8,0x81,2,0x95,1,0x75,8,0x81,1,0x95,5,0x75,1,0x05,8,0x19,1,
  0x29,5,0x91,2,0x95,1,0x75,3,0x91,1,0x95,6,0x75,8,0x15,0,0x25,0x65,
  0x05,7,0x19,0,0x29,0x65,0x81,0,0xc0,
  0x05,1,0x09,2,0xa1,1,0x85,2,0x09,1,0xa1,0,0x05,9,0x19,1,0x29,3,0x15,0,
  0x25,1,0x95,3,0x75,1,0x81,2,0x95,1,0x75,5,0x81,1,0x05,1,0x09,0x30,
  0x09,0x31,0x09,0x38,0x15,0x81,0x25,0x7f,0x75,8,0x95,3,0x81,6,0xc0,0xc0,
  0x05,0x0c,0x09,1,0xa1,1,0x85,3,0x15,0,0x26,0xff,3,0x19,0,0x2a,0xff,3,
  0x75,16,0x95,1,0x81,0,0xc0
};
std::unique_ptr<NimBLEHIDDevice> hid;
NimBLECharacteristic* reports[4]{};
std::atomic<int> pairing{-1}, subscriptions{0};
std::atomic<bool> encrypted{false};
struct ServerEvents final : NimBLEServerCallbacks {
    void onConnect(NimBLEServer* s, NimBLEConnInfo& c) override {
        s->updateConnParams(c.getConnHandle(), 12, 24, 4, 300);
        NimBLEDevice::startSecurity(c.getConnHandle());
    }
    uint32_t onPassKeyDisplay() override {
        const int code = esp_random() % 1000000;
        pairing = code;
        return code;
    }
    void onAuthenticationComplete(NimBLEConnInfo& c) override {
        encrypted = c.isEncrypted() && c.isAuthenticated();
        pairing = -1;
        if (!encrypted) NimBLEDevice::getServer()->disconnect(c.getConnHandle());
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
        encrypted = false;
        subscriptions = 0;
        pairing = -1;
    }
} events;
struct ReportEvents final : NimBLECharacteristicCallbacks {
    void onSubscribe(NimBLECharacteristic* ch, NimBLEConnInfo&, uint16_t value) override {
        for (int i = 1; i <= 3; ++i) if (ch == reports[i]) {
            if (value & 1) subscriptions.fetch_or(1 << i);
            else subscriptions.fetch_and(~(1 << i));
        }
    }
} changes;

bool sendReport(bool ble, Stroke k) {
    uint8_t bytes[8]{};
    int len = 0;
    switch (k.report) {
    case 1: bytes[0] = k.modifiers; bytes[2] = uint8_t(k.code); len = 8; break;
    case 2: bytes[0] = k.modifiers; bytes[3] = uint8_t(k.code); len = 4; break;
    case 3: bytes[0] = uint8_t(k.code); bytes[1] = k.code >> 8; len = 2; break;
    default: return false;
    }
    if (ble) return encrypted && (subscriptions.load() & (1 << k.report)) && reports[k.report] &&
        reports[k.report]->notify(bytes, size_t(len));
#if !ARDUINO_USB_MODE
    if (k.report != 2 && usb.ready()) return usb.SendReport(k.report == 1 ? HID_REPORT_ID_KEYBOARD :
        HID_REPORT_ID_CONSUMER_CONTROL, bytes, len, 15);
#endif
    return false;
}
uint8_t releaseId = 0;
bool releasingBle = false;
uint32_t releaseAt = 0;
}
void Board::initHid() {
#if !ARDUINO_USB_MODE
    USB.begin();
    keyboard.begin();
    consumer.begin();
#endif
}
bool Board::startHid() {
    if (!NimBLEDevice::init("SentCTF Pad")) return false;
    NimBLEDevice::setSecurityAuth(true,true,true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    auto* server = NimBLEDevice::createServer();
    if (!server) return false;
    server->setCallbacks(&events,false);
    server->advertiseOnDisconnect(true);
    hid.reset(new(std::nothrow) NimBLEHIDDevice(server));
    if (!hid) return false;
    hid->setManufacturer("SentCTF");
    // Prototype only; do not claim a third party's Bluetooth vendor ID.
    hid->setPnp(1,0xffff,1,0x0101);
    hid->setHidInfo(0,2);
    hid->setReportMap(descriptor,sizeof(descriptor));
    if (!hid->getOutputReport(1)) return false;
    for (int i = 1; i <= 3; ++i) {
        reports[i] = hid->getInputReport(i);
        if (!reports[i]) return false;
        reports[i]->setCallbacks(&changes);
    }
    if (hw.percent >= 0) hid->setBatteryLevel(hw.percent);
    if (!server->start()) return false;
    auto* adv = NimBLEDevice::getAdvertising();
    if (!adv) return false;
    adv->enableScanResponse(true);
    adv->setAppearance(0x03c1);
    adv->setMinInterval(96);
    adv->setMaxInterval(160);
    return adv->addServiceUUID(NimBLEUUID(uint16_t(0x1812))) && adv->setName("SentCTF Pad") && adv->start();
}
void Board::stopHid() {
    if (releaseId && releasingBle) {
        sendReport(true,{releaseId,0,0});
        releaseId = 0;
    }
    if (NimBLEDevice::isInitialized()) {
        if (auto* adv=NimBLEDevice::getAdvertising()) adv->stop();
        NimBLEDevice::deinit(true);
    }
    hid.reset();
    for (auto& ptr : reports) ptr = nullptr;
    encrypted = remote.connected = false;
    pairing = remote.pin = -1;
    subscriptions = 0;
}
void Board::pollHid() {
#if !ARDUINO_USB_MODE
    remote.usbReady = bool(USB) && (usb.ready() || (releaseId && !releasingBle));
#endif
    remote.connected = encrypted && subscriptions.load();
    remote.pin = pairing;
    if (releaseId && due(millis(),releaseAt)) {
        if ((releasingBle && !remote.connected) || sendReport(releasingBle,{releaseId,0,0})) releaseId = 0;
        else releaseAt=millis()+12;
    }
}
bool Board::press(bool ble, Stroke k) {
    if (releaseId || !sendReport(ble,k)) return false;
    releaseId = k.report;
    releasingBle = ble;
    releaseAt = millis() + (ble ? 35 : 12);
    return true;
}
} // namespace sent
