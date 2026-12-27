#include "types.h"
namespace sent {

bool Data::valid() const {
    if (!me.valid() || used > maxCards || led >= countOf(gains) || contrast >= countOf(contrasts)
        || timeout >= countOf(timers) || effects > 2 || solved >= (1 << challengeCount)) return false;
    for (int i = 0; i < used; ++i) {
        if (slots[i]>maxCards || !contacts[i].valid() || contacts[i].id == me.id) return false;
    }
    return true;
}

int Data::find(uint32_t id) const {
    for (int i = 0; i < used; ++i) if (contacts[i].id == id) return i;
    return -1;
}

int Data::put(const Card& card) {
    if (!card.valid() || card.id == me.id) return -1;
    int at = find(card.id);
    if (at < 0) {
        if (used == maxCards) return -1;
        at = used++;
    }
    if (!slots[at]) {
        bool taken[maxCards+1]{};
        for (unsigned i=0;i<used;++i) if (slots[i]<=maxCards) taken[slots[i]]=true;
        for (int i=1;i<=maxCards;++i) if (!taken[i]) { slots[at]=i; break; }
    }
    contacts[at] = card;
    return at;
}

void Data::erase(int at) {
    if (at < 0 || at >= used) return;
    for (int i = at + 1; i < used; ++i) {
        contacts[i-1] = contacts[i];
        slots[i-1] = slots[i];
    }
    slots[used-1]=0;
    contacts[--used] = Card{};
}

uint8_t Data::teamsMet() const {
    uint8_t result = 0;
    for (int i = 0; i < used; ++i) result |= 1u << contacts[i].team;
    return result;
}

uint32_t Data::achievements() const {
    uint32_t result = (used > 0) | ((used >= 10) << 1) | ((used >= 25) << 2) | ((used >= 50) << 3);
    if (teamsMet() == 15) result |= 1u << 4;
    for (int i = 0; i < used; ++i) {
        if (contacts[i].role == 1) result |= 1u << 5;
        if (contacts[i].role == 2) result |= 1u << 6;
    }
    if (solved) result |= 1u << 7;
    if (solved == (1 << challengeCount) - 1) result |= 1u << 8;
    if (wins >= 3) result |= 1u << 9;
    return result;
}

int Data::xp() const { return used * 3 + bits(solved) * 10 + wins * 2 + snacks; }

bool Flags::valid() const {
    for (int i = 0; i < challengeCount; ++i) {
        const char* s = value[i];
        if (s[flagLength - 1] || strncmp(s, "SCTF{", 5)) return false;
        const int len = strlen(s);
        if (len < 10 || s[len - 1] != '}') return false;
        for (int k = 5; k < len - 1; ++k) {
            if (!((s[k] >= 'a' && s[k] <= 'z') || (s[k] >= '0' && s[k] <= '9') || s[k] == '_')) return false;
        }
        for (int k = 0; k < i; ++k) if (!strcmp(value[k], s)) return false;
    }
    return true;
}

void Buttons::reset(uint8_t mask) {
    previous = stable = blocked = mask;
    deferred = held = 0;
}

Key Buttons::poll(uint8_t raw, uint32_t ms, bool repeat, bool gestures) {
    Key out = None;
    for (int i = 0; i < 4; ++i) {
        const uint8_t bit = 1u << i;
        if ((raw ^ previous) & bit) changed[i] = ms;
        if (((raw ^ stable) & bit) && ms - changed[i] >= 22) {
            stable ^= bit;
            if (stable & bit) {
                downAt[i] = ms;
                repeatAt[i] = ms + 440;
                if (gestures && i != Back) deferred |= bit;
                else if (i != Back) out = Key(i);
            } else {
                if (!(blocked & bit) && i == Back) out = Back;
                if ((deferred & bit) && !(held & bit) && gestures) out = Key(i);
                deferred &= ~bit;
                held &= ~bit;
                blocked &= ~bit;
            }
        }
        if (!(stable & bit) || (blocked & bit)) continue;
        if (i == Back && ms - downAt[i] >= 900) {
            out = Home;
            blocked |= bit;
        } else if (deferred & bit) {
            if (gestures && ms - downAt[i] >= 550 && (!(held & bit) ||
                (repeat && i <= Down && due(ms, repeatAt[i])))) {
                held |= bit;
                repeatAt[i] = ms + 175;
                out = i == Up ? LongUp : i == Down ? LongDown : LongOk;
            }
        } else if (repeat && i <= Down && due(ms, repeatAt[i])) {
            out = Key(i);
            repeatAt[i] = ms + 112;
        }
    }
    previous = raw;
    return out;
}
}  // namespace sent
