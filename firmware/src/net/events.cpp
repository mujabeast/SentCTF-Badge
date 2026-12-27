#include "core/badge.h"

namespace sent {
void Badge::radioTick() {
    if (pendingIr && due(now, pendingAt)) {
        if (hw.beam(pendingIr)) pendingIr = 0;
        else pendingAt = now + 30;
    }
    if (mode == Radio::Link && pendingPong && due(now, pongAt)) {
        hw.send({Kind::Pong, self, pendingPong, pongValue, {}});
        pendingPong = 0;
    }
    if (page == Swap && mode == Radio::Link) {
        swap.tick(hw, now, db.me, &db.profile);
        if (swap.savedAt() >= 0 && !didSave) {
            didSave = true;
            if (!extra(hw,db,swap.savedAt(),swap.fields(),true)) {
                db.slots[swap.savedAt()]=0;
                tell("Short card only");
            }
            react(1);
            mark();
            if (bits(db.teamsMet()) >= 3) solve(9);
            save();
        }
    }
    if (page == Beacon) {
        if (due(now, nextSend) && !pendingIr) {
            hw.beam(irWord(Ir::Lamp, lampId));
            nextSend = now + 1050 + nextRandom() % 200;
        }
        if (due(now, nextAction)) {
            if (hw.timeGet() > 1600000000u) hw.send({Kind::Time, self, 0, hw.timeGet(), {}});
            nextAction = now + 15000;
        }
    }
    if (page == LinkMeter && due(now, nextBucket)) {
        for (int i = 0; i < countOf(spectrum) - 1; ++i) spectrum[i] = spectrum[i + 1];
        spectrum[countOf(spectrum) - 1] = countAir;
        countAir = 0;
        nextBucket = now + 1000;
    }
}

void Badge::receive(const Packet& p, const Peer& peer, uint32_t ms) {
    if (mode != Radio::Link) return;
    now = ms;
    if (page == Swap) {
        swap.receive(p, peer, now, db);
        return;
    }
    if (p.from == self || (p.to && p.to != self)) return;
    if (page == LinkMeter) {
        ++packetCount;
        ++countAir;
    }
    if ((page == Beacon || page == LinkMeter) && p.kind == Kind::Ping && !pendingPong) {
        pendingPong = p.from;
        pongValue = p.value;
        pongAt = now + 10 + nextRandom() % 90;
    }
    if (page == LinkMeter && p.kind == Kind::Pong && p.to == self && p.value == lastPing) {
        roundTrip = now - lastPing;
        ++pongCount;
    }
    if (page == Playing && game.which() == Tag) game.spark(p, self, now);
    if (page == Messages && p.kind == Kind::Text && p.value < unsigned(countOf(messages)) && due(now, msgUntil)) {
        tell(messages[p.value], 2000);
        msgUntil = now + 2200;
    }
    if (page == Announcements && p.kind == Kind::Notice && p.value < unsigned(countOf(notices))) {
        copyText(banner, notices[p.value]);
        fresh = true;
    }
    if (page == Announcements && p.kind == Kind::Time && db.allowTime && p.value > 1600000000u && p.value < 2147483647u) {
        hw.timeSet(p.value);
        tell("Clock set");
    }
}

void Badge::optical(uint32_t word, uint32_t ms) {
    if (!db.ir && page != Factory && page != Beacon) return;
    Ir op;
    uint32_t value;
    if (!readIr(word, op, value)) return;
    now = ms;
    lastOp = int(op);
    lastIr = value;
    ++irCounter;
    if (page == Factory) {
        if (op == Ir::Test && value == fixtureId) irOK = true;
        return;
    }
    if (page == Playing) game.infrared(op, value, db, now, self);
    if (page == Swap && op == Ir::Pair) swap.light(value, now);
    if (page == Quest && questIndex == 3) {
        if (op == Ir::Lamp && value == lampId && irStep != 2) irStep = 1;
        if (op == Ir::Stamp && irStep == 2 && value == self && !due(now, nextAction)) solve(3);
    }
    if (op == Ir::Echo && page == Beacon && value) {
        pendingIr = irWord(Ir::Stamp, value);
        pendingAt = now + 120;
        nextSend = now + 1100;
    }
    if (op == Ir::Ping && (page == IrBench || page == Beacon) && value != self) {
        pendingIr = irWord(Ir::Pong, value);
        pendingAt = now + 100;
    }
    if (op == Ir::Pong && page == IrBench && value == self) tell("IR round trip OK");
}

void Badge::blue(uint32_t token, uint8_t team, int dbm, uint32_t ms) {
    if (mode != Radio::Nearby || !token || token == self || team >= 4 || dbm > 10 || dbm < -127) return;
    now = ms;
    NearbyEntry* slot = &peers[0];
    for (NearbyEntry& entry : peers) {
        if (entry.id == token) {
            slot = &entry;
            break;
        }
        if (!entry.id || (slot->id && now - entry.seen > now - slot->seen)) slot = &entry;
    }
    if (slot->id != token || now - slot->seen > 6500) nearPulse = now + 800;
    *slot = {token, now, dbm, team};
}

int Badge::nearbyCount(int* rssi) const {
    int total = 0, strongest = -127;
    for (auto& p : peers) {
        if (!p.id || now - p.seen > 6500) continue;
        ++total;
        strongest = std::max(strongest, p.signal);
    }
    if (rssi) *rssi = strongest;
    return total;
}

void Badge::drawBeacon() {
    display.header("SENT / BEACON", hw.hw.radio ? "ON" : "ERR");
    display.center(15, "IR lamp active");
    const char* tabs[] = {"Send bulletin", "Send clock", "IR test pulse"};
    display.center(27, tabs[beaconTab]);
    display.center(40, beaconTab == 0 ? notices[beaconMsg] : beaconTab == 1 ? (hw.timeGet() ? "Clock ready" : "Set via USB") : "Aim at test unit");
    display.footer("BACK mode / OK send");
}
}  // namespace sent
