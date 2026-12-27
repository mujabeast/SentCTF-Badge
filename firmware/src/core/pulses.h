#pragma once
#include <stdint.h>
#include <stddef.h>
namespace sent {
// Demodulated pulses. IRM-H638T is active LOW; transmit high pulses with a 38 kHz carrier.
struct Burst {
    uint16_t mark, space;
};
constexpr int burstCount = 34;
void makePulseTrain(uint32_t word, Burst* out);
bool parsePulseTrain(const Burst* in, size_t count, uint32_t& word);
}  // namespace sent
