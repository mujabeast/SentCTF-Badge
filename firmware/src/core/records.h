#pragma once
#include "types.h"
#include <cstddef>
#include <type_traits>

namespace sent::records {
struct Header {
    uint32_t magic, schema, generation, size, crc, headerCrc;
};
constexpr uint32_t schema = 2;
constexpr uint32_t legacy = offsetof(Data, profile);
static_assert(std::is_trivially_copyable<Data>::value && std::is_standard_layout<Data>::value);
static_assert(sizeof(Card) == 52 && sizeof(Flags) == 210 && sizeof(Header) == 24, "Review storage schema");
inline uint32_t dataSize(const Data& db) {
    return uint32_t(offsetof(Data, contacts) + db.used * sizeof(Card));
}
inline Header header(const Data& db, uint32_t generation) {
    const auto length = dataSize(db);
    Header value{modeId, schema, generation, length, crc32(&db, length), 0};
    value.headerCrc = crc32(&value, offsetof(Header, headerCrc));
    return value;
}
inline bool check(const Header& h, size_t fileSize) {
    return h.magic == modeId && (h.schema == schema || h.schema == 1) && h.headerCrc == crc32(&h, offsetof(Header, headerCrc)) &&
           h.size >= (h.schema==1 ? legacy : offsetof(Data, contacts)) && h.size <= sizeof(Data) && fileSize == h.size + sizeof(h);
}
inline bool body(const Header& h, Data& db) {
    if (h.size < (h.schema==1 ? legacy : offsetof(Data, contacts)) || h.size > sizeof(Data) || crc32(&db, h.size) != h.crc) return false;
    const auto* first = reinterpret_cast<const uint8_t*>(&db);
    if (first[offsetof(Data, ir)] > 1 || first[offsetof(Data, ble)] > 1 || first[offsetof(Data, allowTime)] > 1) return false;
    if (db.used>maxCards) return false;
    if (h.schema==1) {
        if (h.size!=legacy+db.used*sizeof(Card)) return false;
        memmove(db.contacts,first+legacy,db.used*sizeof(Card));
        std::fill_n(db.slots,maxCards,0);
        db.profile=Profile{};
        if (!db.valid()) return false;
        db.profile.sync(db);
        if (db.me.link[0]) {
            copyText(db.profile.url[4],db.me.link);
            db.profile.primary=5;
            db.profile.share=128;
            if (!db.profile.valid()) { db.profile=Profile{}; db.profile.sync(db); }
        }
        return true;
    }
    return h.schema==schema && dataSize(db)==h.size && db.valid() && (!db.profile.handle[0] || db.profile.valid());
}
// Header validation happens before reading either body. Try the other slot if the payload failed.
template<class Reader>
int recover(const Header (&h)[2], const bool (&valid)[2], Reader read) {
    const int first = valid[1] && (!valid[0] || int32_t(h[1].generation - h[0].generation) > 0) ? 1 : 0;
    for (int n = 0; n < 2; ++n) {
        const int i = first ^ n;
        if (valid[i] && read(i, h[i])) return i;
    }
    return -1;
}
}  // namespace sent::records
