#include "board.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_partition.h>
#include "core/records.h"

namespace sent {
namespace {
using records::Header;
constexpr const char* files[] = {"/state-a.bin", "/state-b.bin"};

// Initial format only on a completely blank partition. A mount error is not consent to erase.
bool isBlank() {
    const auto* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs");
    if (!part || !part->size) return false;
    uint32_t chunk[128];
    for (size_t offset = 0; offset < part->size; offset += sizeof(chunk)) {
        if (esp_partition_read(part, offset, chunk, sizeof(chunk)) != ESP_OK) return false;
        for (uint32_t word : chunk) if (word != 0xffffffffu) return false;
        if (offset % 65536 == 0) delay(1);
    }
    return true;
}

bool readHeader(int slot, Header& h) {
    if (!LittleFS.exists(files[slot])) return false;
    auto in = LittleFS.open(files[slot], "r");
    if (!in || in.read(reinterpret_cast<uint8_t*>(&h), sizeof(h)) != sizeof(h)) return false;
    return records::check(h, in.size());
}

bool readState(int slot, const Header& h, Data& data) {
    auto in = LittleFS.open(files[slot], "r");
    if (!in || !in.seek(sizeof(h))) return false;
    auto* first = reinterpret_cast<uint8_t*>(&data);
    memset(first, 0, sizeof(data));
    return in.read(first, h.size) == h.size && records::body(h, data);
}
}  // namespace

// Lab records are independent of both the player journal and organiser NVS.
// LittleFS atomically replaces the named file only after a complete write.
bool Board::record(int id, void* data, size_t len, bool write) {
    if (!hw.disk || id < 0 || id > 127) return false;
    char path[24];
    snprintf(path, sizeof(path), "/lab1-%d.bin", id);
    auto* bytes = static_cast<uint8_t*>(data);
    if (!write) {
        if (!LittleFS.exists(path)) return false;
        auto f = LittleFS.open(path, "r");
        uint32_t check;
        return f && f.size() == len + sizeof(check) && f.read(bytes, len) == len &&
            f.read(reinterpret_cast<uint8_t*>(&check), sizeof(check)) == sizeof(check) && check == crc32(data,len);
    }
    const char* tmp = "/lab1.tmp";
    auto f = LittleFS.open(tmp, "w");
    uint32_t check = crc32(data,len);
    bool ok = f && f.write(bytes,len) == len &&
        f.write(reinterpret_cast<uint8_t*>(&check), sizeof(check)) == sizeof(check);
    f.close();
    return ok && LittleFS.rename(tmp,path);
}

bool Board::eraseRecord(int id) {
    if (!hw.disk || id<0 || id>127) return false;
    char path[24];
    snprintf(path,sizeof(path),"/lab1-%d.bin",id);
    return !LittleFS.exists(path) || LittleFS.remove(path);
}

bool Board::updateBegin(uint32_t length) {
    return ESP.getFlashChipSize()==8388608 && !Update.isRunning() && Update.begin(length,U_FLASH);
}
bool Board::updatePart(const uint8_t* bytes,size_t size) {
    return Update.isRunning() && Update.write(const_cast<uint8_t*>(bytes),size)==size;
}
bool Board::updateEnd(bool commit) {
    if (!commit) { if (Update.isRunning()) Update.abort(); return false; }
    return Update.isRunning() && Update.end(false);
}

void Board::mount() {
    hw.disk = LittleFS.begin(false);
    if (!hw.disk && isBlank()) hw.disk = LittleFS.begin(true);
}

bool Board::load(Data& data) {
    if (!hw.disk) return false;
    Header headers[2]{};
    bool found[] = {readHeader(0, headers[0]), readHeader(1, headers[1])};
    stateSlot = records::recover(headers, found, [&data](int slot, const Header& h) {
        return readState(slot, h, data);
    });
    if (stateSlot >= 0) {
        revision = headers[stateSlot].generation;
        return true;
    }
    // Never silently replace a pair of unreadable records or a newer state schema.
    if (LittleFS.exists(files[0]) || LittleFS.exists(files[1])) hw.disk = false;
    return false;
}

bool Board::store(const Data& data) {
    if (!hw.disk || !data.valid()) return false;
    const Header h = records::header(data, revision + 1);
    const uint32_t size = h.size;
    int target = stateSlot == 0 ? 1 : 0;
    auto file = LittleFS.open(files[target], "w");
    if (!file || file.write(reinterpret_cast<const uint8_t*>(&h), sizeof(h)) != sizeof(h) ||
        file.write(reinterpret_cast<const uint8_t*>(&data), size) != size) return false;
    file.flush();
    file.close();
    Header check{};
    if (!readHeader(target, check) || memcmp(&check, &h, sizeof(h))) return false;
    auto in = LittleFS.open(files[target], "r");
    if (!in || !in.seek(sizeof(h))) return false;
    uint8_t block[256];
    for (uint32_t offset = 0; offset < size; offset += sizeof(block)) {
        const size_t n = std::min(size_t(size - offset), sizeof(block));
        if (in.read(block, n) != n || memcmp(block, reinterpret_cast<const uint8_t*>(&data) + offset, n)) return false;
    }
    stateSlot = target;
    revision = h.generation;
    return true;
}

bool Board::event(Flags& flags, bool save) {
    Preferences nvs;
#ifdef SENT_WOKWI
    // Simulation only: keep the local event installation distinct from a real badge.
    const char* ns = "sent-sim";
#else
    const char* ns = "sent-event";
#endif
    if (!nvs.begin(ns, !save)) return false;
    if (save && (!flags.valid() || nvs.putBytes("flags", &flags, sizeof(flags)) != sizeof(flags))) {
        nvs.end();
        return false;
    }
    Flags loaded;
    const bool valid = nvs.getBytesLength("flags") == sizeof(loaded) &&
        nvs.getBytes("flags", &loaded, sizeof(loaded)) == sizeof(loaded) && loaded.valid();
    nvs.end();
    if (!valid || (save && memcmp(&loaded, &flags, sizeof(loaded)))) return false;
    flags = loaded;
    return true;
}
}  // namespace sent
