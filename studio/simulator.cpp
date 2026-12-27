// The only browser adapter. No filesystem, DOM, USB, BLE, Wi-Fi, clock, or event secrets.
#include "core/badge.h"
#include <vector>
#include <new>
using namespace sent;
namespace sent {
void Badge::solve(int) {}
bool Badge::morse() const { return false; }
void Badge::note(const char*,uint32_t) {}
void Badge::puzzleKey(Key k) { if (k==Back) parent(); }
void Badge::drawQuest() {
    display.header(challenges[questIndex]);
    display.center(17,"Use your badge for");
    display.center(29,"the live challenge.");
    display.footer("BACK to challenges");
}
void Badge::line(const char* s,Port port,uint32_t ms) {
    if (port!=Port::Usb || !s || strlen(s)>=maxLine || strncmp(s,"S2 ",3) || asleep() || isBridge()) return;
    now=activity=ms;
    studioCommand(s+3);
}
void Badge::setFromUsb(const char*) {}
void Badge::emitExport() {}
void Badge::exportBegin(Output) { tell("Use USB on badge"); }
}
namespace {
struct Link {
    uint32_t light=0;
    uint8_t wire[wireBytes]{};
};
struct Unit final : Platform {
    Data state;
    bool exists=false, awake=true, paired=false;
    Badge badge{*this};
    Buttons keys;
    uint32_t ms=0, rgb[3]{};
    uint8_t inbox[sizeof(Picture)]{};
    char output[640]{};
    std::vector<uint8_t> records[128];
    Link queue[16];
    unsigned n=0;
    void start(unsigned index,uint32_t time) {
        ms=time;
        awake=true;
        n=0;
        keys=Buttons{};
        output[0]=0;
        hw=Sensors{};
        hw.disk=true;
        hw.oled=true;
        hw.radio=false;
        badge.~Badge();
        new (&badge) Badge(*this);
        badge.begin(ms,(ms+17)*(index+3),0x8100+index);
    }
    bool load(Data& d) override { if (exists) d=state; return exists; }
    bool store(const Data& d) override { state=d; exists=true; return true; }
    bool event(Flags&,bool) override { return false; }
    bool setRadio(Radio mode,uint32_t,uint8_t) override {
        if (mode==Radio::Portal) {
            copyText(hw.apName,"Preview - no Wi-Fi");
            copyText(hw.apKey,"sample");
            return true;
        }
        return mode==Radio::Off || mode==Radio::Link;
    }
    bool record(int id,void* data,size_t len,bool write) override {
        if (id<0 || id>=128) return false;
        auto& v=records[id];
        auto p=static_cast<uint8_t*>(data);
        if (write) v.assign(p,p+len);
        else if (v.size()!=len) return false;
        else memcpy(data,v.data(),len);
        return true;
    }
    bool eraseRecord(int id) override { records[id].clear(); return true; }
    bool send(const Packet& p,const Peer*) override {
        if (n==16 || !paired) return false;
        auto& msg=queue[n++];
        msg.light=0;
        encodePacket(p,msg.wire);
        return true;
    }
    bool beam(uint32_t word) override {
        if (n==16 || !paired) return false;
        queue[n++].light=word;
        return true;
    }
    void print(const char* s,Port) override { copyText(output,s); }
    void inventory() override {}
    void scope() override {}
    void bridge(bool) override {}
    void sleep() override {}
    void timeSet(uint32_t) override {}
    uint32_t timeGet() override { return 0; }
    int demoOtp(uint32_t) override { return -1; }
    bool helper(const char*,const char*) override { return false; }
} units[2];
}
#define API(name) extern "C" __attribute__((export_name(#name)))
API(start) void start(int i,int reset,uint32_t ms) {
    auto& u=units[i&1];
    if (reset) {
        u.exists=false;
        for (auto& v:u.records) v.clear();
    }
    u.start(i&1,ms);
}
API(power) void power(int i) { units[i&1].awake=false; }
API(tick) void tick(uint32_t ms,int a,int b,int paired) {
    for (int i=0;i<2;++i) {
        Unit& u=units[i];
        u.ms=ms;
        u.paired=paired;
        // Only the two local endpoints can exchange simulated IR frames.
        // Mark this capability for the same OLED status path as the hardware.
        u.hw.irTx=u.hw.irRx=paired && units[1-i].awake && u.awake;
        if (!u.awake || (i && !paired)) continue;
        uint8_t raw=i?b:a;
        auto& app=u.badge;
        if (app.current()==Extras && raw&(1<<Back)) app.toolsLab().interrupt();
        auto k=u.keys.poll(raw,ms,app.repeat(),app.current()==Extras);
        if (k!=None) app.key(k,ms);
        app.tick(ms);
    }
    for (int i=0;i<2;++i) {
        auto& u=units[i];
        auto& to=units[1-i];
        const Peer peer{{2,0,0,0,0,uint8_t(i+1)}};
        for (unsigned k=0;paired && to.awake && k<u.n;++k) {
            const auto& msg=u.queue[k];
            Packet packet;
            if (msg.light) to.badge.optical(msg.light,ms);
            else if (decodePacket(msg.wire,wireBytes,packet)) to.badge.receive(packet,peer,ms);
        }
        u.n=0;
    }
}
API(frame) const uint8_t* frame(int i) { return units[i&1].badge.render().data; }
API(lights) const uint32_t* lights(int i) { auto& u=units[i&1]; u.badge.leds(u.rgb); return u.rgb; }
API(info) int info(int i,int field) {
    const auto& u=units[i&1];
    switch (field) {
    case 0: return u.badge.current();
    case 1: return u.badge.selection();
    case 2: return u.badge.data().used;
    case 3: return u.badge.pairing().matched();
    case 4: return u.badge.contrast();
    case 6: return u.badge.radio()==Radio::Portal;
    default: return u.badge.data().xp();
    }
}
API(button) void button(int i,int key) {
    auto& u=units[i&1];
    if (key>=0 && key<=8) u.badge.key(Key(key),u.ms);
}
API(buf) uint8_t* buf(int i) { return units[i&1].inbox; }
API(serial) const char* serial(int i) {
    auto& u=units[i&1];
    u.output[0]=0;
    u.inbox[maxLine]=0;
    u.badge.line(reinterpret_cast<char*>(u.inbox),Port::Usb,u.ms);
    return u.output;
}
API(response) const char* response(int i) { return units[i&1].output; }
API(profile) const Profile* profile(int i) { return &units[i&1].badge.data().profile; }
API(preview) bool preview(int i,int len) {
    Unit& u=units[i&1];
    return u.badge.webPreview(u.inbox,len);
}
