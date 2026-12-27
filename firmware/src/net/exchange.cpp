#include "exchange.h"

namespace sent {
void Exchange::begin(uint32_t ms, uint32_t nonce) {
    *this = Exchange{};
    ours = nonce & irMask;
    if (!ours) ours = 1;
    seed = ours;
    started = nextAir = ms;
    nextBeam = ms + jitter();
}

uint32_t Exchange::jitter() {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 16) % 279;
}

void Exchange::light(uint32_t value, uint32_t ms) {
    if (value == ours || !value || value > irMask || failed() || addressKnown) return;
    if (!theirs || theirs == value || ms - lastLight > 3500) {
        theirs = value;
        lastLight = ms;
    }
}

void Exchange::confirm() {
    if (matched() && !failed()) localOk = true;
}

void Exchange::receive(const Packet& p, const Peer& peer, uint32_t ms, Data& db) {
    if (failed() || !theirs || p.from != theirs || p.to != ours || p.value != code()) return;
    if (!addressKnown) {
        if (p.kind != Kind::Knock || ms - lastLight > 3500) return;
        target = peer;
        addressKnown = true;
    }
    if (!(peer == target)) return;
    if (p.kind == Kind::Ready) remoteOk = true;
    if (p.kind == Kind::Got && sent) ack = true;
    if (p.kind == Kind::Card && localOk && remoteOk && !accepted && p.card.valid()) {
        index = db.put(p.card);
        if (index < 0) {
            full = true;
            return;
        }
        acceptedFields = p.fields;
        accepted = true;
        nextAir = ms;
    }
    if (complete() && !ackUntil) ackUntil = ms + 2700;
}

void Exchange::tick(Platform& hw, uint32_t ms, const Card& me, const Profile* profile) {
    if (failed() || (complete() && due(ms, ackUntil))) return;
    if (!complete() && ms - started > 45000) {
        expired = true;
        return;
    }
    // Continue sending the optical nonce until the other badge knows our address too.
    if (!remoteOk && !accepted && due(ms, nextBeam)) {
        hw.beam(irWord(Ir::Pair, ours));
        nextBeam = ms + 340 + jitter();
    }
    if (!theirs || !due(ms, nextAir)) return;
    nextAir = ms + 260 + jitter() / 3;
    Packet out{Kind::Knock, ours, theirs, code(), {}};
    if (!remoteOk || !addressKnown) hw.send(out);
    if (!addressKnown) return;
    if (localOk && !accepted) {
        out.kind = Kind::Ready;
        hw.send(out, &target);
    }
    if (accepted) {
        out.kind = Kind::Got;
        hw.send(out, &target);
    }
    if (localOk && remoteOk && !ack) {
        // Keep the consent message ahead of each retry, including asymmetric loss.
        if (accepted) {
            out.kind = Kind::Ready;
            hw.send(out, &target);
        }
        out.kind = Kind::Card;
        out.card = me;
        if (profile && !profile->publish(out.fields)) return;
        if (hw.send(out, &target)) sent = true;
    }
}
}  // namespace sent
