#pragma once
#include <cstdint>
#include <cstddef>

namespace sent {
struct Data;
class Platform;
struct PublicFields {
    char text[176]{}; // name|team|status|GitHub|LinkedIn|Telegram|site|custom
    bool valid() const;
    void field(unsigned i, char* dst, size_t n) const;
};
struct Profile {
    uint8_t schema=1, team=0, led=2, contrast=2, timeout=2, effects=1, ir=1, ble=1, clock=0;
    uint8_t layout=0, power=1, idle=2, mood=0, costume=0, cadence=1, react=1, showName=1;
    uint8_t screens=7, interval=10, primary=0, share=0, panel=0, saver=0, reserved[9]{};
    char handle[11]{}, name[21]{}, teamName[17]{}, status[41]{}, url[5][73]{}, pad[25]{};
    bool valid() const;
    bool publish(PublicFields& out) const;
    void sync(const Data& data);
    void apply(Data& data) const;
    const char* qr(int slot) const;
};
static_assert(sizeof(Profile)==512, "wire format");
constexpr int frameCount = 12, pictureId = 50;
struct Picture {
    uint8_t version=1, count=0, loop=1, reserved=0;
    uint16_t delay[frameCount]{};
    uint8_t frames[frameCount][1024]{};
    size_t size() const { return 28 + size_t(count)*1024; }
    bool valid() const;
    unsigned frame(uint32_t elapsed) const;
};
static_assert(sizeof(Picture)==12316, "art format");
bool extra(Platform& platform, const Data& data, int index, PublicFields& fields, bool write);
}  // namespace sent
