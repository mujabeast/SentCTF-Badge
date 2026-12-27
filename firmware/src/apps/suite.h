#pragma once
#include "core/types.h"
#include "core/screen.h"
#include "infrared.h"

namespace sent {
enum Tool : uint8_t { Radar, Trip, Spam, Dash, Demo, Playground, Analyse,
                      Scroll, Universal, Learn, Camera, Media, Macro, Portal, Shelf };
struct PreferencesLab {
    uint8_t profile = 0, interval = 1, camera = 0, platform = 0, macro = 0;
    uint8_t sensitivity = 5, warning = 2;
    uint8_t scroll[3][6] = {{0,1,4,2,3,5},{6,7,4,2,3,5},{8,9,4,2,3,5}};
    uint8_t shortcuts[6][6] = {{10,11,12,13,14,15},{16,17,18,19,20,21},
        {22,23,4,3,2,24},{25,26,27,28,29,30},{31,32,33,34,35,36},{37,38,4,3,2,24}};
};
struct Motion {
    float slow[48]{}, filtered=0, mean=0, variance=0;
    uint32_t first=0, last=0, events[4]{}, total=0, lastMotion=0, window=0;
    int samples=0, intensity=0, high=0, frames=0, fps=0;
    bool alarm=false, ready=false;
    uint8_t trace[62]{};
    void add(const int8_t* iq,uint32_t ms,int sensitivity);
    bool live(uint32_t ms) const { return samples && ms-last<1000; }
};
class Suite {
    Platform& io;
    bool remoteMenu = false, allowBle = false, allowIR = false;
    int pos = 0;
    Tool app = Shelf;
    PreferencesLab cfg, staged;
    Infrared ir;
    uint32_t bookHash=0;
    uint32_t now = 0, changed = 0, noticeUntil = 0, deadline = 0, savedHash = 0;
    char note[22]{};
    bool imported = false, running = false, automatic = false, clicked = false;
    uint32_t tapDue = 0, nextAction = 0, flashUntil = 0;
    int phase = 0, letter = 0;
    Motion motion;
    int view=0, colour=1, cursor=0, alarmCount=0, anomaly=0, baseline=0;
    uint32_t bucket=0;
    uint8_t trend[62]{};
    char pin[9]="00000000";
    void keyAir(Key);
    void drawAir(Screen&);
    void tickAir();
    bool lineAir(const char*);
    bool start(Radio);
    void enter(Tool);
    void save();
    void notify(const char* text);
    void handleRemote(Key);
    void tickRemote();
    void drawRemote(Screen&);
    bool action(int index);
    bool configLine(const char*);
    void drawTitle(Screen&,const char* status);
public:
    Radio mode = Radio::Off;
    explicit Suite(Platform& p): io(p) {}
    void csi(const int8_t* iq,uint32_t ms) {
        if (mode==Radio::Router || mode==Radio::WireRx) motion.add(iq,ms,cfg.sensitivity);
    }
    bool listening() const { return app==Analyse || app==Learn; }
    void capture(const uint16_t* p,int n,uint32_t at) { if (listening()) ir.capture(p,n,at); }
    void companion() { enter(Playground); view=1; }
    void open(bool remote,const Data&,uint32_t);
    void close();
    void interrupt();
    bool key(Key,uint32_t);
    void tick(uint32_t);
    void draw(Screen&);
    uint32_t light() const;
    bool command(const char*);
    bool repeat() const { return app == Media || (app == Scroll && running); }
    int selection() const { return pos; }
    Tool current() const { return app; }
};
} // namespace sent
