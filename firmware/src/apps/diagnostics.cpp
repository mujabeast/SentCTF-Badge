#include "core/badge.h"
#include "pins.h"

namespace sent {
bool Badge::factoryPass() const {
    const auto& h = hw.hw;
    return h.oled && h.pixels && h.irRx && h.irTx && irSent && irOK && h.disk && !dirty &&
        h.percent >= 0 && h.millivolts > 2400 && h.millivolts < 4550 &&
        visualOK && factoryKeys == 15 && usbOK;
}

void Badge::factoryStatus(char* dest, size_t n) const {
    const auto& h = hw.hw;
    snprintf(dest, n, "TEST %s keys=%02X visual=%d oled=%d pixels=%d ir=%d tx=%d gauge=%d mv=%d storage=%d usb=%d\n",
        factoryPass() ? "PASS" : "WAIT", factoryKeys, int(visualOK), int(h.oled), int(h.pixels),
        int(irOK), int(irSent), h.percent, h.millivolts, int(h.disk && !dirty), int(usbOK));
}

void Badge::drawFactory() {
    char text[48];
    auto& h = hw.hw;
    display.header("FACTORY", factoryPass() ? "PASS" : "CHECK");
    snprintf(text, sizeof(text), "KEY %d/4   USB %s", bits(factoryKeys), usbOK ? "OK" : "--");
    display.text(2, 13, text);
    snprintf(text, sizeof(text), "IR %s  SAVE %s", irOK ? "OK" : "--", h.disk && !dirty ? "OK" : "--");
    display.text(2, 23, text);
    snprintf(text, sizeof(text), "BAT %dmV  %d%%", h.millivolts, h.percent);
    display.text(2, 33, text);
    const char* prompt = factoryKeys != 15 ? "Press all four keys" :
                         now - entered < 4050 ? "Check each LED color" : "OK: confirm RGB/OLED";
    display.text(2, 43, visualOK ? "RGB + OLED confirmed" : prompt);
    display.footer("Hold BACK to exit");
}

void Badge::drawTool() {
    char tmp[64];
    auto& h = hw.hw;
    Screen& s = display;
    switch (page) {
    case Swap:
        s.header("SWAP CARDS", "IR");
        if (mode != Radio::Link || !h.irTx || !h.irRx) {
            s.center(23, "Hardware unavailable");
            s.footer("BACK to leave");
        } else if (swap.complete()) {
            s.center(16, dirty ? "Saving..." : "Card saved");
            s.center(31, db.contacts[swap.savedAt()].name, 2);
            s.footer("OK done");
        } else if (swap.failed()) {
            s.center(18, swap.noSpace() ? "Contact list full" : "Exchange timed out");
            if (swap.savedAt() >= 0) s.center(32, "One card received");
            s.footer("OK retry / BACK out");
        } else if (!swap.matched()) {
            s.center(16, "Open Swap on both");
            s.center(28, "Face eyes together");
            s.center(40, "Compare the codes");
            s.footer("BACK to cancel");
        } else {
            snprintf(tmp, sizeof(tmp), "%04lu", (unsigned long)swap.code());
            s.center(15, tmp, 2);
            s.center(35, swap.confirmed() ? "Waiting for card..." : "Share public card?");
            s.footer(swap.confirmed() ? "Keep badges facing" : "OK yes / BACK no");
        }
        break;
    case Nearby: {
        int strength;
        const int total = nearbyCount(&strength);
        s.header("BADGE BLE", mode == Radio::Nearby ? "LIVE" : "OFF");
        snprintf(tmp, sizeof(tmp), "%d", total);
        s.center(16, tmp, 2);
        s.center(34, total == 1 ? "badge nearby" : "badges nearby");
        s.progress(7, 45, 114, strength + 100, 70);
        s.footer("Opt-in / BACK leave");
        break;
    }
    case Announcements:
        s.header("EVENT BEACON");
        s.center(17, mode == Radio::Link ? "Local bulletins" : "Link unavailable");
        s.center(32, *banner ? banner : "Waiting for beacon");
        s.footer(db.allowTime ? "Clock sync enabled" : "BACK : stop");
        break;
    case LinkMeter: {
        s.header("EVENT LINK", mode == Radio::Link ? "CH 6" : "OFF");
        for (int i = 0; i < countOf(spectrum); ++i) {
            int height = int(std::min(21u, spectrum[i]));
            s.box(9 + 5 * i, 34 - height, 3, height + 1);
        }
        snprintf(tmp, sizeof(tmp), "%lu rx   %lu ms", (unsigned long)std::min(packetCount, 9999u),
                 (unsigned long)std::min(roundTrip, 9999u));
        s.center(41, tmp);
        s.footer("OK ping / event only");
        break;
    }
    case IrBench:
        s.header("IR BENCH", "38kHz");
        s.center(16, "SentCTF frames only");
        snprintf(tmp, sizeof(tmp), "RX %lu / op %d", (unsigned long)irCounter, lastOp);
        s.center(28, tmp);
        snprintf(tmp, sizeof(tmp), "Value %05lX", (unsigned long)lastIr);
        s.center(40, tmp);
        s.footer("OK : badge ping");
        break;
    case Bus: {
        snprintf(tmp, sizeof(tmp), "%d", h.devices);
        s.header("I2C BUS", tmp);
        int seen = 0;
        for (int a = 8; a < 120; ++a) {
            if (!(h.bus[a / 8] & (1 << (a % 8)))) continue;
            const int loc = seen++ - offset * 12;
            if (loc < 0 || loc >= 12) continue;
            snprintf(tmp, sizeof(tmp), "0x%02X", a);
            s.text(3 + 31 * (loc % 4), 16 + 12 * (loc / 4), tmp);
        }
        if (!h.devices) s.center(26, "No reply");
        s.footer("OK read / UP DN page");
        break;
    }
    case Bridge:
        s.header("USB <> J5", isBridge() ? "ON" : "OFF");
        s.center(17, "3.3V UART 115200");
        s.center(29, "TX43 RX44 + GND");
        s.center(41, "No VCC connection");
        s.footer(isBridge() ? "OK stop / BACK exit" : "OK : enable bridge");
        break;
    case Logic:
        s.header("QWIIC TRACE");
        s.center(17, "SDA8 + SCL9");
        s.center(29, "USB VCD output");
        s.center(41, scoped ? (h.scopeOk ? "Trace sent" : "Check USB") : "Slow signals only");
        s.footer("OK capture BACK out");
        break;
    case Clock: {
        s.header("TOTP", "PUBLIC KEY");
        const uint32_t epoch = hw.timeGet();
        if (epoch > 1600000000u) {
            const int demo = hw.demoOtp(epoch);
            if (demo >= 0) snprintf(tmp, sizeof(tmp), "%06d", demo);
            else copyText(tmp, "ERROR");
            s.center(19, tmp, 2);
            s.progress(8, 41, 112, 30 - int(epoch % 30), 30);
        } else {
            s.center(20, "Set clock over USB");
            s.center(34, "time EPOCH_SECONDS");
        }
        s.footer("Never use for login");
        break;
    }
    case Codec:
        s.header("USB DATA TOOLS");
        s.center(15, "hex / b64 / unb64");
        s.center(27, "rot13 / crc / sha256");
        s.center(40, "Try: hex SentCTF");
        s.footer("USB : type help");
        break;
    case Health:
        s.header("SYSTEM", h.disk ? "FS OK" : "FS ERR");
        snprintf(tmp, sizeof(tmp), "Heap %lu KiB", (unsigned long)h.freeHeap / 1024);
        s.text(2, 14, tmp);
        snprintf(tmp, sizeof(tmp), "Min %lu KiB", (unsigned long)h.minHeap / 1024);
        s.text(2, 24, tmp);
        snprintf(tmp, sizeof(tmp), "Bat %dmV / %d%%", h.millivolts, h.percent);
        s.text(2, 34, tmp);
        snprintf(tmp, sizeof(tmp), "OLED %02X  IR %s", h.oledAddress, h.irRx && h.irTx ? "OK" : "--");
        s.text(2, 44, tmp);
        s.footer("USB : info");
        break;
    default:
        break;
    }
}
}  // namespace sent
