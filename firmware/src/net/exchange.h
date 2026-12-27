#pragma once
#include "core/types.h"

namespace sent {
class Exchange {
    uint32_t ours = 0, theirs = 0, started = 0, nextBeam = 0, nextAir = 0;
    uint32_t ackUntil = 0, seed = 1, lastLight = 0;
    Peer target;
    bool addressKnown = false, localOk = false, remoteOk = false, sent = false, ack = false;
    bool accepted = false, expired = false, full = false;
    PublicFields acceptedFields;
    int index = -1;
    uint32_t jitter();
public:
    void begin(uint32_t ms, uint32_t nonce);
    void light(uint32_t value, uint32_t ms);
    void receive(const Packet& p, const Peer& peer, uint32_t ms, Data& db);
    void tick(Platform& hw, uint32_t ms, const Card& me, const Profile* profile=nullptr);
    PublicFields& fields() { return acceptedFields; }
    void confirm();
    bool matched() const { return addressKnown; }
    bool confirmed() const { return localOk; }
    bool otherConfirmed() const { return remoteOk; }
    bool complete() const { return accepted && ack; }
    bool failed() const { return expired || full; }
    bool noSpace() const { return full; }
    int savedAt() const { return index; }
    uint32_t code() const { return ((ours ^ theirs) + 1703u) % 10000u; }
    uint32_t nonce() const { return ours; }
};
}  // namespace sent
