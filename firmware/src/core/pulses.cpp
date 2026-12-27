#include "pulses.h"
namespace sent {
void makePulseTrain(uint32_t word, Burst* out) {
    out[0] = {9000, 4500};
    for (unsigned bit = 0; bit < 32; ++bit) {
        out[1 + bit] = {560, uint16_t(word & (1u << bit) ? 1690 : 560)};
    }
    out[33] = {560, 1};
}

bool parsePulseTrain(const Burst* in, size_t count, uint32_t& word) {
    if (!in || count < 33 || count > 35) return false;
    if (in[0].mark < 7550 || in[0].mark > 10450 || in[0].space < 3600 || in[0].space > 5450) return false;
    uint32_t value = 0;
    for (int bit = 0; bit < 32; ++bit) {
        const Burst& pair = in[bit + 1];
        if (pair.mark < 260 || pair.mark > 930 || pair.space < 240 || pair.space > 2100) return false;
        if (pair.space >= 1220) value |= 1u << bit;
        else if (pair.space > 950) return false;
    }
    word = value;
    return true;
}
}  // namespace sent
