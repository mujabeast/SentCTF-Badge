#pragma once
#include "core/types.h"
#include <string>
#include <deque>
#include <vector>
#include <utility>

struct Fake : sent::Platform {
    sent::Data db;
    sent::Flags eventFlags;
    bool saved = false, realEvent = false, asleep = false, bridged = false;
    bool success = true;
    bool staging = false, committed = false, failWrite = false, failCommit = false;
    size_t expectedImage = 0;
    std::vector<uint8_t> inactive;
    bool updateBegin(uint32_t len) override {
        if (staging || !success) return false;
        staging = true;
        expectedImage = len;
        inactive.clear();
        return true;
    }
    bool updatePart(const uint8_t* part, size_t len) override {
        if (!staging || failWrite || len > expectedImage - inactive.size()) return false;
        inactive.insert(inactive.end(), part, part + len);
        return true;
    }
    bool updateEnd(bool commit) override {
        if (!staging) return false;
        staging = false;
        if (!commit || failCommit || inactive.size() != expectedImage) return false;
        committed = true;
        return true;
    }
    uint32_t timestamp = 0;
    sent::Radio mode = sent::Radio::Off;
    std::deque<uint32_t> light;
    std::deque<sent::Packet> air;
    std::string output;
    std::vector<uint8_t> labFiles[128];
    int presses=0, writes=0, emitted=0, stops=0;
    sent::Stroke lastKey;
    bool press(bool ble,sent::Stroke k) override {
        if (!(ble ? remote.connected : remote.usbReady)) return false;
        lastKey=k;
        ++presses;
        output+=std::string("[SIM only] ")+(ble?"BLE":"USB")+" report "+std::to_string(k.report)+
            " mods "+std::to_string(k.modifiers)+" code "+std::to_string(k.code)+"\n";
        return true;
    }
    bool eraseRecord(int id) override {
        if (id<0 || id>=128 || !success) return false;
        labFiles[id].clear();
        return true;
    }
    bool record(int id,void* data,size_t len,bool write) override {
        if (id<0 || id>=128 || !success) return false;
        auto& slot=labFiles[id];
        if (write) {
            auto* bytes=static_cast<uint8_t*>(data);
            slot.assign(bytes,bytes+len);
            ++writes;
        } else {
            if (slot.size()!=len) return false;
            memcpy(data,slot.data(),len);
        }
        return true;
    }
    bool emitIR(const uint16_t*,int count,int hz) override {
        ++emitted;
        output+="[SIM only] IR "+std::to_string(count)+" timings @ "+std::to_string(hz)+" Hz\n";
        return true;
    }
    bool setupLab(const char*,const char*) override { return success; }
    bool load(sent::Data& state) override {
        if (saved) state = db;
        return saved;
    }
    bool store(const sent::Data& state) override {
        if (!success) return false;
        saved = true;
        db = state;
        return true;
    }
    bool event(sent::Flags& flags, bool save) override {
        if (save) {
            eventFlags = flags;
            realEvent = true;
        } else if (realEvent) flags = eventFlags;
        return realEvent;
    }
    bool setRadio(sent::Radio r, uint32_t, uint8_t) override {
        if (r==sent::Radio::Off && mode!=r) ++stops;
        mode = success?r:sent::Radio::Off;
        if (mode==sent::Radio::Portal) {
            sent::copyText(hw.apName,"Preview - no Wi-Fi");
            sent::copyText(hw.apKey,"sample");
        }
        return success;
    }
    bool send(const sent::Packet& p, const sent::Peer* = nullptr) override {
        air.push_back(p);
        return true;
    }
    bool beam(uint32_t word) override {
        light.push_back(word);
        return true;
    }
    void print(const char* text, sent::Port = sent::Port::Usb) override { output += text; }
    void inventory() override {}
    void scope() override {}
    void bridge(bool start) override { bridged = start; }
    void sleep() override { asleep = true; }
    void timeSet(uint32_t epoch) override { timestamp = epoch; }
    uint32_t timeGet() override { return timestamp; }
    int demoOtp(uint32_t) override { return 123456; }
    bool helper(const char*, const char*) override { return false; }
};
