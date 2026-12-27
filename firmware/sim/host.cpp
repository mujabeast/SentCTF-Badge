// A deterministic, offline three-node lab. The UI/core and wire codecs are those
// in the board build. Transport delivery, timing, sensors, and persistence are mocks.
#include "core/badge.h"
#include "core/pulses.h"
#include "../test/fake.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string>

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

using namespace sent;
namespace {
uint32_t ms = 0;
bool optics = true, radio = true, station = true;
struct Unit final : Fake {
    std::unique_ptr<Badge> badge;
    uint32_t token = 0, syncAt = 0;
    int otp = -1;
    bool keyPlugged = false;
    int identity = 0;

    bool mockPhone=false;
    int request=-1;
    bool setupLab(const char* name,const char* value) override {
        if (!strcmp(name,"key") && !strcmp(value,"sim")) { airLab.haveSecret=true; return true; }
        if (!strcmp(name,"join") && !strcmp(value,"00000000")) { request=-2; return true; }
        return false;
    }
    void lampAction(uint8_t v) override {
        if (mode==Radio::Appliance && v==5) {
            airLab.secure=!airLab.secure;
            airLab.colour=airLab.result=0;
        }
        else request=v;
    }
    void inventory() override {
        hw.devices = 0;
        memset(hw.bus, 0, sizeof(hw.bus));
        for (int addr : {0x36, 0x3c, 0x42}) {
            if (addr == 0x42 && !keyPlugged) continue;
            hw.bus[addr / 8] |= uint8_t(1 << (addr % 8));
            ++hw.devices;
        }
        hw.token = keyPlugged;
    }
    void scope() override {
        hw.scopeOk = true;
        output += "[SIM] Two virtual Qwiic signals. Physical VCD capture needs USB.\n";
    }
    uint32_t timeGet() override {
        return timestamp ? timestamp + (ms - syncAt) / 1000 : 0;
    }
    void timeSet(uint32_t epoch) override {
        timestamp = epoch;
        syncAt = ms;
    }
    int demoOtp(uint32_t) override { return otp; }
    bool setRadio(Radio modeNew, uint32_t id, uint8_t team) override {
        token = id;
        if (modeNew == Radio::Trail) {
            snprintf(hw.apName, sizeof(hw.apName), "SIM-Map-%d", identity);
            copyText(hw.apKey, "offline");
        }
        air.clear();
        request=-1;
        if (modeNew==Radio::WireTx || modeNew==Radio::Appliance) copyText(airLab.code,"00000000");
        return Fake::setRadio(modeNew, id, team);
    }
    void restart(bool held, bool beacon) {
        mode = Radio::Off;
        asleep = bridged = false;
        light.clear();
        air.clear();
        output.clear();
        hw.webSolved = false;
        badge = std::make_unique<Badge>(*this);
        badge->begin(ms, 0x581912u * (identity + 1) + ms, uint32_t(0x1100 + identity), held, beacon);
    }
    void prepare(int who, bool beacon) {
        identity = who;
        hw.oled = hw.pixels = hw.irTx = hw.irRx = hw.disk = hw.usb = true;
        hw.oledAddress = 0x3c;
        hw.percent = 88 - 4 * who;
        hw.millivolts = 4030 - 27 * who;
        hw.freeHeap = 158720;
        hw.minHeap = 106496;
        snprintf(hw.mac, sizeof(hw.mac), "02:00:00:00:00:%02X", who & 255);
        inventory();
        saved = true;
        db.me.id = uint32_t(0x1100 + who);
        db.me.team = who % 4;
        const char* names[] = {"Mujabeast", "Pucaru", "Ranger", "Ember", "Nori", "Wisp"};
        copyText(db.me.name, names[who % countOf(names)]);
        if (who == 0) copyText(db.me.link, "https://github.com/mujabeast");
        if (who == 2) db.me.role = 1;
        if (who == 4) db.me.role = 2;
        restart(false, beacon);
    }
};
std::array<Unit, 3> units;
uint32_t advertiseAt = 0;
std::array<Data, 6> records;
bool hasRecord[6]{};

void relay(int source, int destination, const Packet& packet) {
    Unit& target = units[destination];
    if (target.mode != Radio::Link || !radio || target.asleep) return;
    if (packet.kind == Kind::Card && destination == 2) return;
    uint8_t bytes[wireBytes];
    encodePacket(packet, bytes);
    Packet incoming;
    if (!decodePacket(bytes, sizeof(bytes), incoming)) return;
    Peer address{};
    address.addr[5] = uint8_t(units[source].identity + 1);
    target.badge->receive(incoming, address, ms);
}

void advance() {
    const int nodes = station ? 3 : 2;
    for (int i = 0; i < nodes; ++i) {
        Unit& unit = units[i];
        unit.remote.connected=radio && unit.mode==Radio::Remote && unit.mockPhone;
        unit.remote.usbReady=unit.hw.usb;
        if (i<2 && (unit.mode==Radio::Appliance || unit.mode==Radio::WireTx))
            unit.airLab.linked=radio && units[i^1].request!=-1;
        if (i<2 && unit.request!=-1) {
            auto& host=units[i^1];
            bool lamp=host.mode==Radio::Appliance && unit.mode==Radio::Controller;
            unit.airLab.linked=radio && (lamp || (unit.mode==Radio::WireRx && host.mode==Radio::WireTx));
            if (unit.airLab.linked) {
                host.airLab.linked=true;
                unit.airLab.secure=host.airLab.secure;
                if (lamp && unit.request>=0) {
                    bool allowed=!host.airLab.secure || unit.airLab.haveSecret;
                    unit.airLab.result=host.airLab.result=allowed?1:2;
                    if (allowed) host.airLab.colour=unit.request;
                    unit.request=-2;
                }
            }
        }
        if (!unit.asleep) unit.badge->tick(ms);
    }
    for (int i = 0; i < nodes; ++i) {
        Unit& from = units[i];
        while (!from.light.empty()) {
            const uint32_t raw = from.light.front();
            from.light.pop_front();
            if (!optics) continue;
            Burst train[burstCount];
            uint32_t decoded = 0;
            makePulseTrain(raw, train);
            if (!parsePulseTrain(train, burstCount, decoded)) continue;
            for (int j = 0; j < nodes; ++j) {
                Unit& target = units[j];
                if (target.asleep || (i == j && !target.badge->isTesting())) continue;
                if (i == 2 && target.badge->current() == Playing) continue;
                target.badge->optical(decoded, ms);
            }
        }
        while (!from.air.empty()) {
            const Packet packet = from.air.front();
            from.air.pop_front();
            for (int j = 0; j < nodes; ++j) {
                if (i != j) relay(i, j, packet);
            }
        }
    }
    if (radio && due(ms, advertiseAt)) {
        advertiseAt = ms + 420;
        for (int i = 0; i < 2; ++i) {
            auto& other = units[i ^ 1];
            if (other.mode == Radio::Nearby && !other.asleep) {
                units[i].badge->blue(other.token, other.badge->data().me.team, -50 - int(ms / 470 % 10), ms);
            }
        }
    }
}
}  // namespace

EXPORT void lab_init(uint32_t epoch) {
    ms = advertiseAt = 0;
    optics = radio = station = true;
    for (auto& flag : hasRecord) flag = false;
    for (int i = 0; i < 3; ++i) {
        units[i] = Unit{};
        units[i].prepare(i, i == 2);
        units[i].timeSet(epoch);
    }
    advance();
}
EXPORT void lab_advance(uint32_t delta) {
    delta = std::min(delta, 600000u);
    while (delta) {
        const uint32_t step = std::min(delta, 20u);
        ms += step;
        delta -= step;
        advance();
    }
}
EXPORT void lab_links(int mask) {
    optics = mask & 1;
    radio = mask & 2;
    station = mask & 4;
}
EXPORT void lab_key(int i, int key) {
    if (i < 0 || i >= 3 || key < Up || key > LongOk || key==None) return;
    Unit& u = units[i];
    if (u.asleep) {
        u.restart(false, false);
        u.badge->key(Home, ms);
    } else u.badge->key(Key(key), ms);
    advance();
}
EXPORT void lab_input(int i, int channel, const char* text) {
    if (i < 0 || i >= 3 || !text || strlen(text) >= maxLine) return;
    Unit& u = units[i];
    if (u.asleep) return;
    if (channel==0 && !strncmp(text,"sim ",4)) {
        if (!strcmp(text,"sim connect")) u.mockPhone=true;
        else if (!strcmp(text,"sim disconnect")) u.mockPhone=false;
        else if (!strcmp(text,"sim nec")) {
            uint16_t us[67]={9000,4500};
            for (int j=0;j<32;++j) {
                us[2+j*2]=560;
                us[3+j*2]=((0xcb34ed12u>>j)&1)?1690:560;
            }
            us[66]=560;
            u.badge->toolsLab().capture(us,67,ms);
        } else if (!strcmp(text,"sim key")) u.setupLab("key","sim");
        else if (!strcmp(text,"sim burst")) {
            u.airLab.adverts=125;
            u.airLab.repeats=72;
            ++u.airLab.bucket;
        } else { u.output+="[SIM] connect / disconnect / nec / burst / key\n"; return; }
        u.output+="[SIM] Injected test fixture; no physical I/O.\n";
        advance();
        return;
    }
    if (!strncmp(text,"wifi ",5) || !strncmp(text,"lampkey ",8)) {
        u.output+="[SIM] Never enter credentials here. No CSI hardware.\n";
        return;
    }
    if (channel == 2) {
        if (u.mode == Radio::Blue && radio) u.badge->note(text, ms);
        else u.output += "[SIM] Open Blue Note and enable radio.\n";
    } else if (channel == 3) {
        if (u.mode == Radio::Trail && radio) {
            u.hw.webSolved = !strcmp(text, "map");
            u.output += u.hw.webSolved ? "[SIM] Trail complete.\n" : "[SIM] Check the trail.\n";
        } else u.output += "[SIM] Open Trail Map first.\n";
    } else if (u.bridged) {
        u.output += std::string(channel == 1 ? "[SIM USB] " : "[SIM J5] ") + text + "\n";
    } else if (!strncmp(text, "event ", 6)) {
        u.output += "Practice badges only. Use the separate USB provisioning tool for real badges.\n";
    } else u.badge->line(text, channel == 1 ? Port::Uart : Port::Usb, ms);
    advance();
}
EXPORT void lab_set(int i, int property, int value) {
    if (i < 0 || i >= 3) return;
    Unit& u = units[i];
    switch (property) {
    case 0:
        u.hw.percent = std::clamp(value, -1, 100);
        u.hw.millivolts = value < 0 ? -1 : 3180 + u.hw.percent * 10;
        break;
    case 1:
        u.keyPlugged = value;
        u.inventory();
        break;
    case 2:
        u.badge->save();
        u.restart(value != 0, i == 2);
        break;
    case 3:
        u.otp = value;
        break;
    case 4:
        u.hw.usb = value;
        break;
    case 5:
        if (i == 1 && (value == 1 || (value >= 3 && value <= 5)) && value != u.identity) {
            u.badge->save();
            records[u.identity] = u.db;
            hasRecord[u.identity] = true;
            u = Unit{};
            u.prepare(value, false);
            if (hasRecord[value]) {
                u.db = records[value];
                u.restart(false, false);
            }
            u.timeSet(units[0].timeGet());
        }
        break;
    default: break;
    }
}
EXPORT size_t lab_output(int i, char* dest, size_t maxBytes) {
    if (i < 0 || i >= 3 || !dest || maxBytes == 0) return 0;
    auto& log = units[i].output;
    size_t length = std::min(log.size(), maxBytes - 1);
    memcpy(dest, log.data(), length);
    dest[length] = 0;
    log.erase(0, length);
    return length;
}
EXPORT uint32_t lab_time(int i) {
    return i >= 0 && i < 3 ? units[i].timeGet() : 0;
}
EXPORT void lab_frame(int i, uint8_t* bitmap, uint32_t* values) {
    if (i < 0 || i >= 3 || !bitmap || !values) return;
    Unit& unit = units[i];
    Badge& b = *unit.badge;
    memcpy(bitmap, b.render().data, 1024);
    b.leds(values);
    values[3] = b.current();
    values[4] = int(b.radio());
    values[5] = b.selection();
    values[6] = b.data().used;
    values[7] = b.data().solved;
    values[8] = b.contrast();
    values[9] = b.asleep();
    values[10] = b.data().me.team;
    values[11] = unit.identity;
    values[12] = unit.keyPlugged;
    values[13] = unit.hw.percent + 1;
    values[14] = unit.bridged;
    values[15] = unit.hw.usb;
}
