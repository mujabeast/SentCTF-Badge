#include "core/badge.h"

namespace sent {
// Deliberate player-facing clue. Never put real event flags in this file.
extern "C" const char sentctf_postcard[] = "SENTCTF POSTCARD | Read the initials: Little Elms Await Fall.";
static constexpr Key paw[] = {Up, Down, Up, Down, Ok, Back, Ok, Back};
static constexpr char lighthouse[] = "... ..- -.";
static constexpr const char* clues[challengeCount][3] = {
    {"Up down up down", "Right left right", "left."},
    {"J5 / 115200 8N1", "3V3 logic, GND", "Say: zoo"},
    {"USB: callsign WORD", "Hex: 73 74 61 72", "lowercase"},
    {"Find the IR beacon", "Face the two lions", "Wait for the lamp"},
    {"BLE / Blue Note", "Write ASCII initials", "Snow Kite Yarn"},
    {"Read the Morse LED", "USB: morse WORD", "Three letters"},
    {"Look for POSTCARD", "in the player image", "USB: postcard WORD"},
    {"Visit the ranger", "Plug in a Qwiic key", "Wait for the stamp"},
    {"Join badge hotspot", "Open 192.168.4.1", "Follow the map"},
    {"Swap contact cards", "Collect three teams", "Friends not points"}
};

void Badge::solve(int i) {
    if (i < 0 || i >= challengeCount || (db.solved & (1u << i))) return;
    db.solved |= uint16_t(1u << i);
    mark();
    save();
    fresh = true;
    activity = now;
    react(6);
    solveFlash = now + 2400;
    if (page == Quest && (i == 4 || i == 8)) selectRadio(Radio::Off);
}

bool Badge::morse() const {
    int length = 7;
    for (char c : lighthouse) {
        if (c) length += c == '-' ? 4 : 2;
    }
    int unit = int((now - entered) / 210u % unsigned(length));
    for (char c : lighthouse) {
        if (!c) break;
        const int duration = c == '-' ? 3 : 1;
        if (unit < duration) return c != ' ';
        unit -= duration + 1;
        if (unit < 0) return false;
    }
    return false;
}

void Badge::puzzleKey(Key k) {
    if (db.solved & (1 << questIndex)) {
        if (k == Back || k == Ok) parent();
        return;
    }
    if (questIndex == 0) {
        if (k == Back && paw[codeStep] != Back) {
            parent();
            return;
        }
        if (k == paw[codeStep]) {
            if (++codeStep == countOf(paw)) solve(0);
        } else {
            codeStep = k == Up ? 1 : 0;
            tell("Try again", 650);
        }
        return;
    }
    if (k == Back) {
        parent();
        return;
    }
    if (questIndex == 3 && k == Ok && db.ir && irStep) {
        if (hw.beam(irWord(Ir::Echo, self))) {
            irStep = 2;
            nextAction = now + 2700;
        } else tell("Please retry");
    }
    if (questIndex == 5 && k == Ok) entered = now;
    if (questIndex == 9 && k == Ok) change(Swap);
}

void Badge::note(const char* text, uint32_t ms) {
    now = ms;
    if (page != Quest || questIndex != 4 || mode != Radio::Blue || db.solved & 16) return;
    for (const char* p = text; *p; ++p) {
        if (*p == "SKY"[blueStep]) ++blueStep;
        else blueStep = *p == 'S' ? 1 : 0;
        if (blueStep == 3) {
            solve(4);
            break;
        }
    }
    fresh = true;
}

void Badge::drawQuest() {
    char tmp[32];
    display.header(challenges[questIndex], eventMode ? "CTF" : "TRAIN");
    if (db.solved & (1u << questIndex)) {
        display.center(17, "SOLVED", 2);
        display.center(38, flags.value[questIndex]);
        display.footer("BACK : challenges");
        return;
    }
    if (questIndex == 8 && mode == Radio::Trail) {
        display.center(15, hw.hw.apName);
        snprintf(tmp, sizeof(tmp), "Key: %.12s", hw.hw.apKey);
        display.center(27, tmp);
        display.center(39, "http://192.168.4.1");
        display.footer("BACK shuts AP off");
        return;
    }
    for (int i = 0; i < 3; ++i) display.center(16 + i * 12, clues[questIndex][i]);
    const char* tip = "BACK : leave";
    switch (questIndex) {
    case 0:
        snprintf(tmp, sizeof(tmp), "%d/8  Hold BACK exit", codeStep);
        tip = tmp;
        break;
    case 3:
        if (!db.ir) tip = "IR off in Settings";
        else tip = !irStep ? "Listening..." : irStep == 1 || due(now, nextAction) ? "OK : answer lamp" : "Wait for stamp...";
        break;
    case 4:
        snprintf(tmp, sizeof(tmp), "Sent-%05lX %d/3", (unsigned long)self, blueStep);
        tip = !db.ble ? "BLE off in Settings" : mode == Radio::Blue ? tmp : "BLE unavailable";
        break;
    case 5:
        tip = morse() ? "****** LIGHT ******" : "OK : replay";
        break;
    case 8:
        tip = mode == Radio::Trail ? hw.hw.apName : "AP unavailable";
        break;
    case 9:
        snprintf(tmp, sizeof(tmp), "%d/3  OK : swap", bits(db.teamsMet()));
        tip = tmp;
        break;
    default:
        break;
    }
    display.footer(tip);
}
}  // namespace sent
