#include "badge.h"
#include <cstdlib>
#include <cctype>

namespace sent {
extern "C" const char sentctf_postcard[];
static bool decimal(const char* s, uint32_t& value) {
    if (!s || !*s) return false;
    uint32_t result = 0;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9') return false;
        const uint32_t next = uint32_t(*s - '0');
        if (result > (UINT32_MAX - next) / 10) return false;
        result = result * 10 + next;
    }
    value = result;
    return true;
}

void Badge::printInfo() {
    char status[300];
    if (!usb.unlocked && !(startedHeld && page==Factory)) {
        snprintf(status,sizeof(status),"INFO SentCTF %s fs=%d oled=%02X factory=%d beacon=%d install=0\n",
            version,int(hw.hw.disk),hw.hw.oledAddress,page==Factory,beaconMode);
        hw.print(status);
        return;
    }
    snprintf(status, sizeof(status),
        "INFO SentCTF %s id=%08lX handle=%s team=%d role=%d event=%d contacts=%u solved=%d "
        "battery=%d mv=%d heap=%lu lowHeap=%lu fs=%d oled=%02X factory=%d beacon=%d install=%d pack=%08lX\n",
        version, (unsigned long)db.me.id, db.me.name, db.me.team, db.me.role, eventMode,
        unsigned(db.used), bits(db.solved), hw.hw.percent, hw.hw.millivolts,
        (unsigned long)hw.hw.freeHeap, (unsigned long)hw.hw.minHeap, hw.hw.disk,
        hw.hw.oledAddress, page == Factory, beaconMode,
        startedHeld && page == Factory, (unsigned long)db.packId);
    hw.print(status);
}

void Badge::setFromUsb(const char* input) {
    const char* sep = strchr(input, ' ');
    uint32_t n;
    if (!sep) {
        hw.print("ERR set FIELD VALUE\n");
        return;
    }
    const char* s = sep + 1;
    if (!strncmp(input, "name ", 5) && isName(s)) copyText(db.me.name, s);
    else if (!strncmp(input, "team ", 5) && decimal(s, n) && n < 4) db.me.team = uint8_t(n);
    else if (!strncmp(input, "role ", 5) && startedHeld && page==Factory && decimal(s, n) && n < 3) db.me.role = uint8_t(n);
    else if (!strncmp(input, "link ", 5) && (isLink(s) || !strcmp(s, "-"))) {
        Profile next=db.profile;
        next.sync(db);
        copyText(next.url[4],!strcmp(s,"-") ? "" : s);
        next.primary=*next.url[4] ? 5 : 0;
        next.share=(next.share & 127) | (next.primary ? 128 : 0);
        if (!next.valid()) { hw.print("ERR profile\n"); return; }
        next.apply(db);
    }
    else if (!strncmp(input, "id ", 3) && startedHeld && page == Factory &&
             decimal(s, n) && n && db.used == 0) {
        db.me.id = bootId = n;
    }
    else {
        hw.print("ERR invalid or locked field\n");
        return;
    }
    mark();
    hw.print(save() ? "OK set\n" : "ERR storage\n");
    fresh = true;
}

void Badge::exportBegin(Output fmt) {
    exportKind = fmt;
    exportAt = 0;
    hw.print(fmt == Output::Csv ? "BEGIN CSV\nhandle,team,role,url\r\n" : "BEGIN VCARD\n");
}

void Badge::emitExport() {
    if (exportAt >= db.used) {
        hw.print("END CARDS\n");
        tell("Export finished");
        exportKind = Output::None;
        return;
    }
    const Card& c = db.contacts[exportAt++];
    char line[224];
    if (exportKind == Output::Csv) {
        snprintf(line, sizeof(line), "\"%s\",\"%s\",\"%s\",\"%s\"\r\n", c.name, teams[c.team], roles[c.role], c.link);
    } else {
        snprintf(line, sizeof(line),
            "BEGIN:VCARD\r\nVERSION:3.0\r\nN:%s;;;;\r\nFN:%s\r\nORG:SentCTF;%s\r\nTITLE:%s\r\n%s%s%sEND:VCARD\r\n",
            c.name, c.name, teams[c.team], roles[c.role], *c.link ? "URL:" : "", c.link, *c.link ? "\r\n" : "");
    }
    hw.print(line);
}

static bool loadPack(const char* source, Flags& flags) {
    for (int i = 0; i < challengeCount; ++i) {
        const char* end = strchr(source, ',');
        if ((i < challengeCount - 1) != (end != nullptr)) return false;
        const size_t n = end ? size_t(end - source) : strlen(source);
        if (!n || n >= flagLength) return false;
        memcpy(flags.value[i], source, n);
        flags.value[i][n] = 0;
        if (end) source = end + 1;
    }
    return flags.valid();
}

void Badge::line(const char* input, Port port, uint32_t ms) {
    if (page == Sleep || isBridge() || !input || !*input || strlen(input) >= maxLine) return;
    now = activity = ms;
    dim = false;
    if (port==Port::Usb && !strncmp(input,"S2 ",3)) { studioCommand(input+3); return; }
    if (usb.pending!=Idle || usb.type) return;
    if (port == Port::Uart) {
        if (page == Quest && questIndex == 1) {
            if (!strcmp(input, "zoo")) hw.print("Three letters. What animal barks? Reply: answer XXX\n", port);
            else if (!strcmp(input, "answer DOG")) {
                solve(1);
                hw.print("Look at the badge.\n", port);
            } else hw.print("Try: zoo\n", port);
        }
        return;
    }
    if (page == Extras && lab.command(input)) return;
    if (page == Factory) usbOK = true;
    char raw[maxLine];
    copyText(raw, input);
    char* arg = strchr(raw, ' ');
    if (arg) *arg++ = 0;
    else arg = raw + strlen(raw);
    const char* cmd = raw;
    if (exportKind != Output::None) return;
    uint32_t n;
    if (!strcmp(cmd, "help")) {
        hw.print("SentCTF | info | test | time UNIX | contacts export csv|vcf\n"
                 "set name HANDLE | set team 0..3 | set role 0..2 | set link https://... or -\n"
                 "hex | b64 | unb64 | rot13 | sha256 | crc + space and TEXT\n"
                 "Challenges: enter a puzzle first. Never use real secrets here.\n");
    } else if (!strcmp(cmd, "info")) printInfo();
    else if (!strcmp(cmd, "set")) {
#ifdef ARDUINO
        if (!startedHeld) {
            if (page!=Tagline || strlen(arg)>=sizeof(usb.legacy)) { hw.print("ERR go home\n"); return; }
            copyText(usb.legacy,arg);
            usb.request=0;
            studioAsk(Legacy);
            return;
        }
#endif
        setFromUsb(arg);
    }
    else if (!strcmp(cmd, "test")) {
        if (page != Factory) change(Factory);
        usbOK = true;
        char result[200];
        factoryStatus(result, sizeof(result));
        hw.print(result);
    } else if (!strcmp(cmd, "event")) {
        if (!startedHeld || page != Factory) {
            hw.print("ERR hold OK on power-up for event install\n");
            return;
        }
        Flags pending;
        if (!loadPack(arg, pending)) {
            hw.print("ERR malformed event pack\n");
            return;
        }
        bool changed = !eventMode || memcmp(&flags, &pending, sizeof(flags));
        if (changed) {
            db.solved = 0;
            mark();
            if (!save()) {
                hw.print("ERR storage\n");
                return;
            }
        }
        if (!hw.event(pending, true)) {
            hw.print("ERR event storage\n");
            return;
        }
        flags = pending;
        eventMode = true;
        if (db.packId != crc32(&flags, sizeof(flags))) {
            db.packId = crc32(&flags, sizeof(flags));
            mark();
        }
        hw.print(save() ? "OK event\n" : "ERR event state\n");
    } else if (!strcmp(cmd, "time") && decimal(arg, n) && n > 1600000000u && n < 2147483647u) {
        hw.timeSet(n);
        hw.print("OK time\n");
    } else if (!strcmp(cmd, "contacts") && (!strcmp(arg, "export csv") || !strcmp(arg, "export vcf") || !strcmp(arg, "export"))) {
        change(Export);
        pos[Export] = !strcmp(arg, "export vcf");
        exportUntil = now + 30000;
        awaitingApproval = true;
        hw.print("CONFIRM press OK on badge within 30s\n");
    } else if (page == Quest && ((questIndex == 2 && !strcmp(cmd, "callsign")) ||
               (questIndex == 5 && !strcmp(cmd, "morse")) || (questIndex == 6 && !strcmp(cmd, "postcard")))) {
        const char* answer = questIndex == 2 ? "star" : questIndex == 5 ? "SUN" : "LEAF";
        if (!strcmp(answer, arg)) {
            solve(questIndex);
            hw.print("OK solved; see display\n");
        } else hw.print("Try the clue again\n");
    } else if (page == Quest && questIndex == 6 && !strcmp(cmd, "gallery")) {
        hw.print(sentctf_postcard);
        hw.print("\n");
    } else if (!strcmp(cmd, "crc")) {
        char result[16];
        snprintf(result, sizeof(result), "%08lX\n", (unsigned long)crc32(arg, strlen(arg)));
        hw.print(result);
    } else if (!strcmp(cmd, "rot13") || !strcmp(cmd, "hex")) {
        char value[maxLine * 2 + 2];
        int pos = 0;
        for (const char* p = arg; *p; ++p) {
            if (cmd[0] == 'h') {
                const char* alphabet = "0123456789ABCDEF";
                value[pos++] = alphabet[uint8_t(*p) >> 4];
                value[pos++] = alphabet[*p & 15];
            } else {
                char c = *p;
                if (c >= 'a' && c <= 'z') c = char('a' + (c - 'a' + 13) % 26);
                else if (c >= 'A' && c <= 'Z') c = char('A' + (c - 'A' + 13) % 26);
                value[pos++] = c;
            }
        }
        value[pos++] = '\n';
        value[pos] = 0;
        hw.print(value);
    } else if (!hw.helper(cmd, arg)) hw.print("ERR type help\n");
}
}  // namespace sent
