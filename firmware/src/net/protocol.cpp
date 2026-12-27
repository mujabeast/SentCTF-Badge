#include "core/types.h"

namespace sent {
// These checks detect corruption, not identity. No private data or scoring trust on the link.
uint32_t crc32(const void* bytes, size_t n) {
    auto p = static_cast<const uint8_t*>(bytes);
    uint32_t crc = 0xffffffff;
    while (n--) {
        crc ^= *p++;
        for (int i = 0; i < 8; ++i) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}
static void put32(uint8_t* p, uint32_t value) {
    for (int i = 0; i < 4; ++i) p[i] = uint8_t(value >> (8 * i));
}
static uint32_t get32(const uint8_t* p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= uint32_t(p[i]) << (8 * i);
    return v;
}

void encodePacket(const Packet& packet, uint8_t* wire) {
    memset(wire, 0, wireBytes);
    memcpy(wire, "SCTF", 4);
    wire[4] = 2;
    wire[5] = uint8_t(packet.kind);
    put32(wire + 6, packet.from);
    put32(wire + 10, packet.to);
    put32(wire + 14, packet.value);
    if (packet.kind == Kind::Card) {
        put32(wire + 18, packet.card.id);
        wire[22] = packet.card.team;
        wire[23] = packet.card.role;
        memcpy(wire + 24, packet.card.name, shortName);
        memcpy(wire + 35, packet.card.link, urlLength);
        memcpy(wire + 68,packet.fields.text,sizeof(packet.fields));
    }
    put32(wire + wireBytes - 4, crc32(wire, wireBytes - 4));
}

bool decodePacket(const uint8_t* w, size_t n, Packet& packet) {
    if (!w || n != wireBytes || memcmp(w, "SCTF\2", 5) || w[5] < 1 || w[5] > uint8_t(Kind::Rank)) return false;
    if (get32(w + n - 4) != crc32(w, n - 4)) return false;
    packet = Packet{};
    packet.kind = Kind(w[5]);
    packet.from = get32(w + 6);
    packet.to = get32(w + 10);
    packet.value = get32(w + 14);
    if (!packet.from || packet.from > irMask || packet.to > irMask) return false;
    if (packet.kind == Kind::Card) {
        packet.card.id = get32(w + 18);
        packet.card.team = w[22];
        packet.card.role = w[23];
        memcpy(packet.card.name, w + 24, shortName);
        memcpy(packet.card.link, w + 35, urlLength);
        memcpy(packet.fields.text,w+68,sizeof(packet.fields));
        if (!packet.card.valid() || !packet.fields.valid()) return false;
    }
    return true;
}

static uint8_t check8(uint32_t bits) {
    uint8_t c = 0x53;
    for (int i = 23; i >= 0; --i) {
        const bool different = ((c >> 7) ^ (bits >> i)) & 1;
        c = uint8_t(c << 1) ^ (different ? 7 : 0);
    }
    return c;
}
uint32_t irWord(Ir type, uint32_t value) {
    uint32_t header = (uint32_t(type) << 20) | (value & irMask);
    return (header << 8) | check8(header);
}
bool readIr(uint32_t word, Ir& type, uint32_t& value) {
    uint8_t opcode = word >> 28;
    if (!opcode || opcode > uint8_t(Ir::Test) || check8(word >> 8) != uint8_t(word)) return false;
    type = Ir(opcode);
    value = (word >> 8) & irMask;
    return true;
}
}  // namespace sent
