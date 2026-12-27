#pragma once
#include <stdint.h>
#include <stdlib.h>
#include "profile.h"
#include <cstring>
#include <cstdio>
#include <algorithm>

namespace sent {
constexpr const char* version = "2.0.0-rc1";
constexpr int maxCards = 512;
constexpr int challengeCount = 10;
constexpr int flagLength = 21;
constexpr int shortName = 11;
constexpr int urlLength = 33;
constexpr int maxLine = 320;
constexpr const char* teams[] = {"Red", "Blue", "Green", "Yellow"};
constexpr const char* roles[] = {"Player", "Organiser", "Sponsor"};
constexpr uint32_t colours[] = {0xff301e, 0x209aff, 0x22ff72, 0xffaf10};
constexpr const char* messages[] = {"GG!", "Need a teammate?", "Coffee?", "Nice meeting you", "Rematch?"};
constexpr const char* notices[] = {"Welcome to SentCTF", "Meet at the den", "Workshop open", "Photo at the stage", "Water break!"};
constexpr const char* challenges[] = {
    "Paw Print", "Copper Whiskers", "Call Sign", "Lightkeeper", "Blue Note",
    "Night Watch", "ROM Postcard", "Ranger Key", "Trail Map", "United Pride"
};
constexpr uint32_t timers[] = {60, 120, 300, 600, 0};
constexpr uint8_t gains[] = {0, 4, 12, 26, 49, 76};
constexpr uint8_t contrasts[] = {5, 44, 90, 150, 210, 255};

template<typename T, size_t N> constexpr int countOf(const T (&)[N]) { return int(N); }
template<size_t N> void copyText(char (&to)[N], const char* from) {
    const size_t n = std::min(N - 1, strlen(from));
    memmove(to, from, n);
    memset(to + n, 0, N - n);
}
inline int wrap(int value, int bound) { return (value % bound + bound) % bound; }
inline bool due(uint32_t now, uint32_t deadline) { return int32_t(now - deadline) >= 0; }
inline int bits(uint32_t value) { return __builtin_popcount(value); }
inline bool isName(const char* value, size_t maxLen = shortName - 1) {
    if (!value || !*value || strlen(value) > maxLen) return false;
    for (size_t i = 0; value[i]; ++i) {
        const char c = value[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || (i && (c == '-' || c == '.'))) continue;
        return false;
    }
    return true;
}
inline bool isLink(const char* value) {
    if (!value[0]) return true;
    if (strncmp(value, "https://", 8) || !value[8] || strlen(value) >= urlLength) return false;
    for (auto p = value + 8; *p; ++p) {
        if (*p < 33 || *p > 126 || strchr("\"'<>\\,;`", *p)) return false;
    }
    return true;
}

enum Key : uint8_t { Up, Down, Back, Ok, Home, None, LongUp, LongDown, LongOk };
enum class Radio : uint8_t { Off, Link, Nearby, Blue, Trail, Remote, Monitor, Survey, Router, WireTx, WireRx, Appliance, Controller, Portal };
enum class Port : uint8_t { Usb, Uart };
enum class Ir : uint8_t { Pair = 1, Shot, Hit, Choice, Answer, Lamp, Echo, Stamp, Ping, Pong, Test };
enum class Kind : uint8_t { Knock = 1, Ready, Card, Got, Text, Notice, Ping, Pong, Spark, Buzz, Time, Rank };

struct Card {
    uint32_t id = 0;
    uint8_t team = 0, role = 0;
    char name[shortName] = {};
    char link[urlLength] = {};
    bool valid() const {
        return id && team < 4 && role < 3 && !name[shortName - 1] && !link[urlLength - 1]
            && isName(name) && isLink(link);
    }
};

struct Data {
    Card me;
    uint8_t led = 2, contrast = 2, timeout = 2, effects = 1;
    bool ir = true, ble = true, allowTime = false;
    uint16_t solved = 0, used = 0, wins = 0, snacks = 0;
    uint16_t best[8]{};
    uint32_t packId = 0;  // Prevent practice solves carrying across event changes.
    Profile profile;
    uint16_t slots[maxCards]{}; // stable, 1 based. Zero for a legacy short card.
    Card contacts[maxCards]{};
    uint8_t teamsMet() const;
    int find(uint32_t id) const;
    int put(const Card& card);
    void erase(int index);
    int xp() const;
    uint32_t achievements() const;
    bool valid() const;
};

struct Flags {
    char value[challengeCount][flagLength]{};
    bool valid() const;
};

// In-memory packet only. The air format is serialized explicitly in protocol.cpp.
struct Peer {
    uint8_t addr[6]{};
    bool operator==(const Peer& other) const { return !memcmp(addr, other.addr, 6); }
};
struct Packet {
    Kind kind = Kind::Ping;
    uint32_t from = 0, to = 0, value = 0;
    Card card;
    PublicFields fields{};
};
constexpr int wireBytes = 248;
uint32_t crc32(const void* bytes, size_t n);
void encodePacket(const Packet& packet, uint8_t* wire);
bool decodePacket(const uint8_t* wire, size_t n, Packet& packet);
uint32_t irWord(Ir type, uint32_t value);
bool readIr(uint32_t word, Ir& type, uint32_t& value);
constexpr uint32_t irMask = 0xfffff;
constexpr uint32_t lampId = 0x5a17c;
constexpr uint32_t fixtureId = 0x1d345;
constexpr uint32_t modeId = 0x53435446;
constexpr uint8_t stationBytes[] = {'P','R','I','D','E',1,0x5a,0xa5};

struct Sensors {
    int percent = -1, millivolts = -1;
    bool oled = false, pixels = false, irTx = false, irRx = false;
    bool disk = false, radio = true, token = false, usb = false;
    uint8_t oledAddress = 0;
    uint32_t freeHeap = 0, minHeap = 0;
    uint8_t bus[16]{};
    int devices = 0;
    bool webSolved = false, scopeOk = false;
    char apName[20] = "SentCTF-Lab";
    char apKey[13] = "practice";
    char mac[18] = "--";
};

struct Stroke {
    uint8_t report = 1, modifiers = 0;
    uint16_t code = 0;
};
struct Telemetry {
    bool linked=false, failed=false, haveSecret=false, secure=false;
    uint8_t colour=0, result=0;
    char code[9]{};
    int channels[11]{}, signal[4]{}, adverts=0, repeats=0;
    uint32_t bucket=0;
};
struct RemoteState {
    bool usbReady = false, connected = false;
    int pin = -1;
};
class Platform {
public:
    Sensors hw;
    RemoteState remote;
    Telemetry airLab;
    virtual bool eraseRecord(int) { return false; }
    virtual bool updateBegin(uint32_t) { return false; }
    virtual bool updatePart(const uint8_t*,size_t) { return false; }
    virtual bool updateEnd(bool) { return false; }
    virtual bool press(bool, Stroke) { return false; }
    virtual bool record(int, void*, size_t, bool) { return false; }
    virtual bool emitIR(const uint16_t*, int, int) { return false; }
    virtual bool setupLab(const char*, const char*) { return false; }
    virtual void lampAction(uint8_t) {}
    virtual ~Platform() = default;
    virtual bool load(Data& state) = 0;
    virtual bool store(const Data& state) = 0;
    virtual bool event(Flags& flags, bool save) = 0;
    virtual bool setRadio(Radio mode, uint32_t token, uint8_t team) = 0;
    virtual bool send(const Packet& packet, const Peer* peer = nullptr) = 0;
    virtual bool beam(uint32_t word) = 0;
    virtual void print(const char* text, Port port = Port::Usb) = 0;
    virtual void inventory() = 0;
    virtual void scope() = 0;
    virtual void bridge(bool start) = 0;
    virtual void sleep() = 0;
    virtual void timeSet(uint32_t epoch) = 0;
    virtual uint32_t timeGet() = 0;
    virtual int demoOtp(uint32_t epoch) = 0;
    virtual bool helper(const char* cmd, const char* arg) = 0;
};

class Buttons {
    uint8_t previous = 0, stable = 0, blocked = 0, deferred = 0, held = 0;
    uint32_t changed[4]{}, downAt[4]{}, repeatAt[4]{};
public:
    void reset(uint8_t mask);
    Key poll(uint8_t raw, uint32_t ms, bool repeat = true, bool gestures = false);
};
}  // namespace sent
