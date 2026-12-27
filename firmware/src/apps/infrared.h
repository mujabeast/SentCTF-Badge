#pragma once
#include "core/types.h"
#include "core/screen.h"
namespace sent {
struct Capture {
    enum Protocol : uint8_t { Raw, NEC, Samsung, Sony, RC5, RC6, Invalid } protocol = Invalid;
    static constexpr int limit = 359;
    uint16_t us[limit]{}, count=0, address=0, command=0;
    uint8_t bits=0;
    bool repeat=false;
    bool decode(const uint16_t* pulses,int n);
    bool similar(const Capture&) const;
};
class Infrared {
    struct Label { char name[13]{}; uint8_t favourite=0; };
    struct Entry { Label tag; Capture wave; };
    Capture recent[4];
    Label labels[8]{};
    int index=0, size=0, offset=0, device=0, slot=0, state=0, kind=0;
    uint32_t last=0;
    bool frozen=false, verified=false;
    void browse(Platform&);
    bool load(Platform&,Entry&);
    void send(Platform&,int);
public:
    struct Directory {
        char devices[6][12] = {"TV","AirCon","Fan","Projector","Speaker","Other"};
        uint8_t recent[6]={0,1,2,3,4,5};
        uint8_t binds[6][2]{};
    } book;
    const char* notice=nullptr;
    bool sent=false;
    void begin(Platform&,int);
    bool key(Platform&,Key);
    bool line(Platform&,const char*);
    void draw(Screen&);
    void capture(const uint16_t*,int,uint32_t);
};
} // namespace sent
