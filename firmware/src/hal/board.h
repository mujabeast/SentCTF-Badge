#pragma once
#include "core/badge.h"
#include "pins.h"

namespace sent {
class Board final : public Platform {
    struct Line {
        char buf[maxLine]{};
        size_t used = 0;
        bool overflow = false;
    } lines[2];
    Radio active = Radio::Off;
    bool bridgeOn = false;
    bool shPanel = pins::sh1106;
    uint32_t nextRefresh = 0, nextBattery = 0, nextScreen = 0, nextRetry = 0;
    uint32_t lastPixels[3] = {~0u, ~0u, ~0u};
    uint8_t cached[1024]{};
    uint8_t contrast = 0;
    bool wholeScreen = true;
    int stateSlot = -1;
    uint32_t revision = 0;
    Buttons keys;
    bool startLab();
    void stopLab();
    void pollLab(Badge&);
    void initHid();
    void pollHid();
    bool startHid();
    void stopHid();
    void busInit();
    void show(const Screen& frame, uint8_t brightness);
    void displayInit();
    void battery();
    void lights(const uint32_t* rgb);
    void initTiming();
    void pollLight(Badge& app);
    void pollSerial(Badge& app);
    void pollRadio(Badge& app);
    void radioStop();
    void mount();
    void pumpBridge();
public:
    bool setupLab(const char*,const char*) override;
    void lampAction(uint8_t) override;
    bool emitIR(const uint16_t*,int,int) override;
    bool press(bool bluetooth, Stroke stroke) override;
    bool updateBegin(uint32_t) override;
    bool updatePart(const uint8_t*,size_t) override;
    bool updateEnd(bool) override;
    bool eraseRecord(int) override;
    bool record(int id, void* data, size_t len, bool write) override;
    void begin(Badge& app);
    void poll(Badge& app);
    bool load(Data& db) override;
    bool store(const Data& db) override;
    bool event(Flags& flags, bool save) override;
    bool setRadio(Radio mode, uint32_t token, uint8_t team) override;
    bool send(const Packet& packet, const Peer* peer = nullptr) override;
    bool beam(uint32_t word) override;
    void print(const char* text, Port port = Port::Usb) override;
    void inventory() override;
    void scope() override;
    void bridge(bool start) override;
    void sleep() override;
    void timeSet(uint32_t epoch) override;
    uint32_t timeGet() override;
    int demoOtp(uint32_t epoch) override;
    bool helper(const char* cmd, const char* arg) override;
};
}  // namespace sent
