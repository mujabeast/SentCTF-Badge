#include "badge.h"
#include "assets/lions.h"
#include <new>

namespace sent {
static constexpr const char* top[] = {"Meet people", "Challenges", "Games", "Tools", "My QR", "Settings", "About", "Sleep", "Security Lab", "Remote Control"};
static constexpr const char* social[] = {"Swap cards", "My contacts", "Nearby badges", "Quick messages", "Event beacon", "Achievements", "USB export"};
static constexpr const char* tools[] = {"Event link", "Badge BLE", "IR bench", "I2C inventory", "Serial bridge", "Logic trace", "2FA practice", "Data tools", "Health"};
static constexpr const char* settings[] = {"Handle", "Team", "Role", "LED level", "LED effect", "Contrast", "Sleep after", "IR features", "BLE features", "Beacon clock", "Self-test", "Reset badge"};
static constexpr const char* effects[] = {"Still", "Pulse", "Chase"};
static constexpr const char* alpha = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-.";

int Badge::nextRandom() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return int(rng & 0x7fffffff);
}

void Badge::defaultProfile() {
    // Data contains the contact book; never put a full temporary on the ESP32 stack.
    db.~Data();
    new (&db) Data();
    db.me.id = bootId;
    snprintf(db.me.name, sizeof(db.me.name), "Lion%04X", unsigned(bootId & 65535));
    db.me.team = bootId % 4;
}

void Badge::begin(uint32_t ms, uint32_t seed, uint32_t id, bool testing, bool beacon) {
    now = entered = activity = ms;
    bootId = id ? id : 1;
    rng = seed ? seed : bootId;
    beaconMode = beacon;
    startedHeld = testing;
    self = 1 + nextRandom() % irMask;
    if (!hw.load(db) || !db.valid()) defaultProfile();
    bootId = db.me.id;
    db.profile.sync(db);
    lastAwards=db.achievements();
    reactionAt=homeAt=now;
    readPicture();
    solveFlash = nearPulse = lowSince = ms;
#ifdef SENT_WEB
    eventMode=false;
#else
    eventMode = hw.event(flags, false) && flags.valid();
#endif
    const uint32_t pack = eventMode ? crc32(&flags, sizeof(flags)) : 0;
    if (db.packId != pack) {
        db.packId = pack;
        db.solved = 0;
        mark();
    }
#ifndef SENT_WEB
    if (!eventMode) {
        for (int i = 0; i < challengeCount; ++i) {
            snprintf(flags.value[i], flagLength, "SCTF{practice_%02d}", i + 1);
        }
    }
#endif
    onBoot(testing);
}

void Badge::onBoot(bool testing) {
    if (testing) change(Factory);
    else if (beaconMode) change(Beacon);
    else change(Boot);
}

void Badge::mark() {
    dirty = true;
    dirtyDue = now + 1200;
}

bool Badge::save() {
    db.profile.sync(db);
    if (!dirty) return true;
    if (!db.valid() || !hw.store(db)) {
        dirtyDue = now + 10000;
        tell("SAVE FAILED", 3200);
        return false;
    }
    dirty = false;
    return true;
}

void Badge::tell(const char* t, uint32_t ms) {
    copyText(toastText, t);
    noticeEnd = now + ms;
    fresh = true;
}

void Badge::selectRadio(Radio next) {
    if (mode == next) return;
    hw.hw.radio = hw.setRadio(next, self, db.me.team);
    mode = hw.hw.radio ? next : Radio::Off;
    if (!hw.hw.radio) tell("Radio unavailable", 3000);
}

void Badge::change(Page dest) {
    if (dest == Sleep && !save() && !low) return;
    if (page == Factory && dest != Factory) startedHeld = false;
    if (rawGate) {
        hw.bridge(false);
        rawGate = false;
    }
    if (dest != Export) {
        exportKind = Output::None;
        awaitingApproval = false;
    }
    if (dest == Swap || dest == IrBench || (dest == Playing && (game.which() == Duel || game.which() == Rps))) {
        if (!db.ir) {
            tell("IR off in Settings");
            return;
        }
    }
    if (dest == Nearby && !db.ble) {
        tell("BLE off in Settings");
        return;
    }
    if (page == Extras) lab.close();
    if (dest!=Tagline) studioClose();
    if (page==Tagline && dest!=Tagline) { reaction=0; secret=0; }
    if (dest!=About) presses=0;
    if (dest==Tagline || dest==MyQr) db.profile.sync(db);
    if (dest==Tagline) {
        homeAt=now;
        // Carry an outcome back to the face instead of timing it out under a game or swap result.
        if (reaction && page!=Tagline && now-reactionAt<90000u) reactionAt=now;
    }
    if (dest==Playing) gameOver=false;
    if (dest==Detail) {
        cardText=PublicFields{};
        extra(hw,db,pos[Cards],cardText,false);
    }
    linkSlot=dest==MyQr ? db.profile.primary : 0;
    detailRow=0;
    page = dest;
    entered = now;
    fresh = true;
    noticeEnd = now;
    msgUntil = now;
    toastText[0] = 0;
    nextSend = nextAction = now;
    pendingIr = lastIr = pendingPong = 0;
    pos[Cards] = std::min(pos[Cards], std::max(0, int(db.used) - 1));
    irCounter = 0;
    countAir = 0;
    offset = 0;
    Radio next = Radio::Off;
    switch (page) {
    case Swap:
        swap.begin(now, 1 + nextRandom() % irMask);
        didSave = false;
        next = Radio::Link;
        break;
    case Nearby:
        for (auto& entry : peers) entry = NearbyEntry{};
        next = Radio::Nearby;
        break;
    case Messages:
    case Announcements:
    case Beacon:
        banner[0] = 0;
        next = Radio::Link;
        break;
    case LinkMeter:
        next = Radio::Link;
        packetCount = pongCount = roundTrip = lastPing = 0;
        nextBucket = now + 1000;
        std::fill(spectrum, spectrum + countOf(spectrum), 0u);
        break;
    case Playing:
        if (game.which() == Tag) next = Radio::Link;
        break;
    case Quest:
        codeStep = irStep = blueStep = 0;
        if (!(db.solved & (1u << questIndex))) {
            if (questIndex == 4 && db.ble) next = Radio::Blue;
            if (questIndex == 8) {
                hw.hw.webSolved = false;
                next = Radio::Trail;
            }
            if (questIndex == 9 && bits(db.teamsMet()) >= 3) solve(9);
        }
        break;
    case Bus:
        hw.inventory();
        break;
    case Logic:
        scoped = false;
        break;
    case EditName:
        copyText(editing, db.me.name);
        letter = idx = 0;
        break;
    case Export:
        exportKind = Output::None;
        exportAt = 0;
        pos[Export] = 0;
        break;
    case Factory:
        factoryKeys = 0;
        visualOK = usbOK = irOK = irSent = false;
        hw.inventory();
        mark();
        save();
        break;
    default:
        break;
    }
    selectRadio(next);
    if (dest == Sleep) hw.sleep();
}

void Badge::home() {
    if (beaconMode) change(Beacon);
    else change(Tagline);
}

void Badge::startGame(GameId id) {
    game.begin(id, now, nextRandom());
    change(Playing);
}

int Badge::items(Page p) const {
    switch (p) {
    case Main: return countOf(top);
    case Social: return countOf(social);
    case Quests: return challengeCount;
    case Games: return countOf(games);
    case Tools: return countOf(tools);
    case Setup: return countOf(settings);
    case Messages: return countOf(messages);
    case Cards: return db.used;
    case Medals: return countOf(awards);
    default: return 0;
    }
}

void Badge::menuItem(int i, char* label, char* val) const {
    const char* name = "";
    const char* value = "";
    char num[16]{};
    switch (page) {
    case Main:
        name = top[i];
        if (i == 0) snprintf(num, sizeof(num), "%u", unsigned(db.used));
        if (i == 1) snprintf(num, sizeof(num), "%d/%d", bits(db.solved), challengeCount);
        break;
    case Social:
        name = social[i];
        if (i == 1) snprintf(num, sizeof(num), "%u", unsigned(db.used));
        break;
    case Quests:
        name = challenges[i];
        value = (db.solved >> i) & 1u ? "*" : "-";
        break;
    case Games:
        name = games[i];
        break;
    case Tools:
        name = tools[i];
        break;
    case Messages:
        name = messages[i];
        break;
    case Cards:
        if (i < db.used) {
            const auto& c = db.contacts[i];
            name = c.name;
            value = teams[c.team];
        }
        break;
    case Medals:
        name = awards[i];
        value = db.achievements() & (1 << i) ? "*" : "-";
        break;
    case Setup:
        name = settings[i];
        switch (i) {
        case 0: value = db.me.name; break;
        case 1: value = teams[db.me.team]; break;
        case 2: value = roles[db.me.role]; break;
        case 3: snprintf(num, sizeof(num), "%u/5", unsigned(db.led)); break;
        case 4: value = effects[db.effects]; break;
        case 5: snprintf(num, sizeof(num), "%u/6", unsigned(db.contrast + 1)); break;
        case 6:
            if (db.profile.power==2) value="60s";
            else if (timers[db.timeout]) snprintf(num,sizeof(num),"%us",unsigned(timers[db.timeout])*(db.profile.power==0?6:1));
            else value = "Off";
            break;
        case 7: value = db.ir ? "On" : "Off"; break;
        case 8: value = db.ble ? "On" : "Off"; break;
        case 9: value = db.allowTime ? "On" : "Off"; break;
        default: break;
        }
        break;
    default:
        break;
    }
    snprintf(label, 22, "%.19s", name);
    snprintf(val, 16, "%.15s", num[0] ? num : value);
}

void Badge::choose() {
    int index = pos[page];
    switch (page) {
    case Main: {
        constexpr Page pages[] = {Social, Quests, Games, Tools, MyQr, Setup, About, Sleep, Extras, Extras};
        selectedFrom = page;
        change(pages[index]);
        if (page == Extras) lab.open(index == 9, db, now);
        break;
    }
    case Social: {
        constexpr Page pages[] = {Swap, Cards, Nearby, Messages, Announcements, Medals, Export};
        selectedFrom = page;
        change(pages[index]);
        break;
    }
    case Quests:
        questIndex = index;
        change(Quest);
        break;
    case Games:
        startGame(GameId(index));
        break;
    case Tools: {
        constexpr Page pages[] = {LinkMeter, Nearby, IrBench, Bus, Bridge, Logic, Clock, Codec, Health};
        selectedFrom = Tools;
        change(pages[index]);
        break;
    }
    case Cards:
        if (db.used) change(Detail);
        break;
    case Messages:
        if (due(now, nextAction)) {
            bool sent = hw.send({Kind::Text, self, 0, uint32_t(index), {}});
            tell(sent ? "Sent to open rooms" : "Send failed");
            nextAction = now + 2100;
        } else tell("Please wait");
        break;
    case Medals:
        tell(db.achievements() & (1 << index) ? "Unlocked!" : "Not yet");
        break;
    case Setup:
        switch (index) {
        case 0: change(EditName); return;
        case 1: db.me.team = (db.me.team + 1) % 4; break;
        case 2: tell("Set by organiser"); return;
        case 3: db.led = (db.led + 1) % countOf(gains); break;
        case 4: db.effects = (db.effects + 1) % countOf(effects); break;
        case 5: db.contrast = (db.contrast + 1) % countOf(contrasts); break;
        case 6: if (db.profile.power==2) { tell("Saver fixed at 60s"); return; } db.timeout = (db.timeout + 1) % countOf(timers); break;
        case 7: db.ir = !db.ir; break;
        case 8: db.ble = !db.ble; break;
        case 9: db.allowTime = !db.allowTime; break;
        case 10: change(Factory); return;
        case 11: change(Reset); return;
        }
        mark();
        break;
    default:
        break;
    }
}

void Badge::parent() {
    switch (page) {
    case Social: case Quests: case Games: case Tools: case Setup: case About:
        change(Main);
        break;
    case MyQr:
        change(selectedFrom == Tagline ? Tagline : Main);
        break;
    case Swap: case Cards: case Messages: case Medals: case Announcements: case Export:
        change(Social);
        break;
    case Detail: change(Cards); break;
    case Delete: change(Detail); break;
    case Quest: change(Quests); break;
    case Playing: change(Games); break;
    case Nearby: change(selectedFrom == Tools ? Tools : Social); break;
    case LinkMeter: case IrBench: case Bus: case Bridge: case Logic: case Clock: case Codec: case Health:
        change(Tools);
        break;
    case Reset: case Confirm: case EditName: change(Setup); break;
    default: home(); break;
    }
}

void Badge::profileEdit(Key k) {
    if (k == Up || k == Down) {
        letter = wrap(letter + (k == Up ? -1 : 1), int(strlen(alpha)));
        return;
    }
    if (k == Back) {
        if (idx == 0) change(Setup);
        else {
            --idx;
            editing[idx] = 0;
            letter = 0;
        }
        return;
    }
    if (k == Ok && (letter == 0 || idx == shortName - 1)) {
        if (isName(editing)) {
            copyText(db.me.name, editing);
            mark();
            change(Setup);
        } else tell("Use A-Z / 0-9 / _");
        return;
    }
    if (k == Ok && idx < shortName - 1) {
        editing[idx++] = alpha[letter];
        editing[idx] = 0;
        letter = 0;
    }
}

bool Badge::repeat() const {
    if (page == Extras) return lab.repeat();
    if (page == Playing) return game.repeatInput();
    return items(page) > 0 || page == EditName;
}

void Badge::key(Key k, uint32_t ms) {
    if (k == None) return;
    const bool waking=saverOn() || page==Sleep;
    now = activity = ms;
    fresh=true;
    if (usb.pending!=Idle || usb.type) { studioKey(k); return; }
    if (waking && db.profile.react) react(2);
    if (page==About && k==Ok) {
        dim=false;
        presses = now-lastPress < 1000 ? presses+1 : 1;
        lastPress=now;
        offset=1-offset;
        if (presses==5) { home(); react(9); presses=0; }
        return;
    }
    if (page==Tagline && k==Back) {
        secret=now-lastPress<800 ? secret+1 : 1;
        lastPress=now;
        if (secret==4) { react(8); secret=0; }
    } else secret=0;
    dim = false;
    fresh = true;
    toastText[0] = 0;
    if (page == Sleep || page == Boot || k == Home) {
        home();
        return;
    }
    if (page == Extras) {
        if (!lab.key(k, ms)) change(Main);
        return;
    }
    if (page == Factory) {
        if (k == Ok && factoryKeys == 15 && now - entered >= 4050) visualOK = true;
        if (k <= Ok) factoryKeys |= 1 << k;
        return;
    }
    if (page == Beacon) {
        if (k == Up || k == Down) beaconMsg = wrap(beaconMsg + (k == Up ? -1 : 1), countOf(notices));
        if (k == Back) beaconTab = (beaconTab + 1) % 3;
        if (k == Ok) {
            if (beaconTab == 0) {
                bool sent = hw.send({Kind::Notice, self, 0, uint32_t(beaconMsg), {}});
                tell(sent ? "Broadcast queued" : "Radio unavailable");
            } else if (beaconTab == 1) {
                if (hw.timeGet() > 1600000000u) {
                    hw.send({Kind::Time, self, 0, hw.timeGet(), {}});
                    tell("Clock sent");
                } else tell("Set time over USB");
            } else {
                hw.beam(irWord(Ir::Test, fixtureId));
                tell("IR test pulse");
            }
        }
        return;
    }
    if (page == Playing) {
        if (!game.input(k, db, now)) parent();
        if (game.updated) {
            mark();
            game.updated = false;
        }
        return;
    }
    if (page == Quest) {
        puzzleKey(k);
        return;
    }
    if (page == EditName) {
        profileEdit(k);
        return;
    }
    if (page == Tagline) {
        if (k == Up) {
            selectedFrom = Tagline;
            change(MyQr);
        } else if (k == Down) change(Swap);
        else if (k == Ok) change(Main);
        return;
    }
    if (k == Back) {
        parent();
        return;
    }
    const int count = items(page);
    if (count) {
        if (k == Up || k == Down) pos[page] = wrap(pos[page] + (k == Up ? -1 : 1), count);
        if (k == Ok) choose();
        return;
    }
    switch (page) {
    case Swap:
        if (k != Ok) break;
        if (swap.failed()) change(Swap);
        else if (swap.complete()) parent();
        else if (swap.matched()) swap.confirm();
        else tell("Align both IR eyes");
        break;
    case MyQr:
        if (k==Up || k==Down || k==Ok) cycleLink(k==Up ? -1 : 1);
        break;
    case Detail:
        if (offset && (k==Up || k==Down)) cycleLink(k==Up ? -1 : 1);
        else if (k==Up) detailRow=(detailRow+1)%3;
        else if (k==Down) change(Delete);
        if (k==Ok) { offset=1-offset; linkSlot=0; if (offset) cycleLink(1); }
        break;
    case Delete:
        if (k == Ok && db.used) {
            bool saved=clearContacts(pos[Cards]);
            change(Cards);
            tell(saved ? "Contact removed" : "Storage error");
        }
        break;
    case Export:
        if (k == Up || k == Down) pos[Export] ^= 1;
        if (k == Ok) {
            awaitingApproval = false;
            exportBegin(pos[Export] ? Output::Vcard : Output::Csv);
        }
        break;
    case Bridge:
        if (k == Ok) {
            rawGate = !rawGate;
            hw.bridge(rawGate);
        }
        break;
    case Bus:
        if (k == Ok) hw.inventory();
        if (k == Up || k == Down) offset = wrap(offset + (k == Down ? 1 : -1), std::max(1, (hw.hw.devices + 11) / 12));
        break;
    case Logic:
        if (k == Ok) {
            hw.scope();
            scoped = true;
        }
        break;
    case IrBench:
        if (k == Ok) {
            if (hw.beam(irWord(Ir::Ping, self))) tell("Badge ping sent");
            else tell("IR not available");
        }
        break;
    case LinkMeter:
        if (k == Ok && due(ms, nextAction)) {
            lastPing = now;
            roundTrip = 0;
            if (!hw.send({Kind::Ping, self, 0, lastPing, {}})) tell("No radio");
            nextAction = now + 1000;
        }
        break;
    case Reset:
        if (k == Ok) change(Confirm);
        break;
    case Confirm:
        if (k == Up) {
            bool ok=playerReset();
            std::fill(pos, pos + Count, 0);
            home();
            tell(ok ? "Profile reset" : "Reset not saved");
        }
        break;
    default:
        break;
    }
}

void Badge::activityTick() {
    if (dirty && due(now, dirtyDue)) save();
    if (page == Sleep) return;
    const int battery = hw.hw.percent;
    if (battery >= 0 && battery <= 8) {
        if (!low) {
            low = true;
            lowSince = now;
            tell("Low battery", 3200);
        }
        if (battery <= 2 && hw.hw.millivolts > 2400 && hw.hw.millivolts < 3400 &&
            !hw.hw.usb && now - lowSince > 12000) {
            change(Sleep);
            return;
        }
    } else low = false;
    if (beaconMode || page == Factory || page == Bridge || page == Boot) return;
    if (page == Playing && game.running() && now - activity < 180000) return;
    if (page == Quest && mode == Radio::Trail) {
        if (now - entered < 90000) return;
        if (now - entered >= 180000) {
            change(Quests);
            tell("Hotspot closed");
            return;
        }
    }
    if (usb.pending!=Idle || usb.type) return;
    const auto power=db.profile.power;
    const uint32_t timerMs = power==2 ? 60000u : timers[db.timeout] * (power==0 ? 6000u : 1000u);
    dim = timerMs && (now - activity >= std::min(power==0 ? 600000u : 45000u, timerMs / 2));
    if (timerMs && now - activity >= timerMs) change(Sleep);
}

void Badge::tick(uint32_t ms) {
    now = ms;
    if (studioActive() && due(now,usb.until)) {
        if (usb.pending!=Idle) studioReply("ERR","TIMEOUT");
        studioClose();
    }
    if (reaction && now-reactionAt>=(page==Tagline ? 4200u : 90000u)) reaction=0;
    if (page==Playing && game.ended() && !gameOver) {
        gameOver=true;
        react(game.won() ? 3 : 4);
    }
    const uint32_t earned=db.achievements();
    if (earned&~lastAwards && reaction==0) react(5);
    lastAwards=earned;
    if (page == Extras) lab.tick(now);
    if (page == Boot && now - entered >= 1550) home();
    if (page == Sleep) return;
    if (page == Playing) {
        game.tick(db, hw, now, self);
        if (game.updated) {
            mark();
            game.updated = false;
        }
    }
    if (page == Quest && !(db.solved & (1 << questIndex))) {
        if (questIndex == 7 && due(now, nextAction)) {
            hw.inventory();
            nextAction = now + 1200;
            if (hw.hw.token) solve(7);
        }
        if (questIndex == 8 && hw.hw.webSolved) solve(8);
    }
    if (page == Export && awaitingApproval && due(now, exportUntil)) {
        parent();
        hw.print("ERR export expired\n");
    }
    if (page == Export && exportKind != Output::None) emitExport();
    if (page == Factory && due(now, nextSend)) {
        if (hw.beam(irWord(Ir::Test, fixtureId))) irSent = true;
        nextSend = now + 900;
    }
    radioTick();
    activityTick();
}

void Badge::drawHome() {
    if (page == Boot) {
        display.image(1, 5, splashLion, 64, 53);
        display.text(68, 10, "SentCTF");
        display.box(68, 21, 55, 1);
        display.text(68, 27, "BADGE OS");
        display.text(68, 39, eventMode ? "EVENT" : "PRACTICE");
        display.progress(68, 52, 54, int(now - entered), 1550);
        return;
    }
    drawFace();
}

void Badge::drawMenu() {
    const char* title = "SentCTF";
    switch (page) {
    case Social: title = "MEET PEOPLE"; break;
    case Games: title = "ARCADE"; break;
    case Quests: title = "CHALLENGES"; break;
    case Tools: title = "FIELD TOOLS"; break;
    case Setup: title = "SETTINGS"; break;
    case Cards: title = "CONTACTS"; break;
    case Messages: title = "QUICK MESSAGES"; break;
    case Medals: title = "ACHIEVEMENTS"; break;
    default: break;
    }
    int n = items(page);
    if (!n) {
        display.header(title);
        display.center(21, "No contacts yet");
        display.center(36, "Try Swap cards");
        display.footer("BACK : return");
        return;
    }
    const int at = pos[page];
    char buffer[22];
    snprintf(buffer, sizeof(buffer), "%d/%d", at + 1, n);
    display.header(title, buffer);
    const int first = std::clamp(at - 1, 0, std::max(0, n - 4));
    for (int i = first; i < std::min(n, first + 4); ++i) {
        char label[22]{}, value[16]{};
        menuItem(i, label, value);
        display.row(i - first, label, i == at, value);
    }
    display.footer(page == Messages ? "OK send / BACK leave" : page == Setup ? "OK change  BACK exit" : "OK open  BACK return");
}

void Badge::drawDetails() {
    char tmp[48];
    switch (page) {
    case MyQr: case Detail: drawContact(); break;
    case Delete:
        display.header("REMOVE CARD?");
        display.center(24, db.contacts[pos[Cards]].name, 2);
        display.footer("OK delete  BACK no");
        break;
    case Export:
        display.header("USB EXPORT");
        display.center(16, awaitingApproval ? "PC requests cards" : "Your PC gets cards");
        display.row(2, "CSV", !pos[Export]);
        display.row(3, "vCard", pos[Export]);
        display.footer(exportKind == Output::None ? "OK : share via USB" : "Sending... BACK stop");
        break;
    case EditName:
        display.header("HANDLE", "UP/DN");
        display.center(16, editing[0] ? editing : "_", 2);
        if (!letter || idx == shortName - 1) copyText(tmp, "OK : save name");
        else snprintf(tmp, sizeof(tmp), "OK : add %c", alpha[letter]);
        display.center(39, tmp);
        display.footer("BACK erase or exit");
        break;
    case Reset: case Confirm:
        display.header("FACTORY RESET");
        display.center(17, "Profile, cards, art,");
        display.center(29, "games and remotes?");
        display.center(41, "Event pack remains");
        display.footer(page == Reset ? "OK next / BACK no" : "UP erase / BACK no");
        break;
    case About:
        if (!offset) {
            display.header("NTU Sentinels", "v2");
            display.center(14,"Hardware badge");
            display.center(23,"designed by Mujabeast");
            display.center(36,"Artwork by Pucaru");
            display.footer("OK info / BACK exit");
        } else {
            display.header("SentCTF",version);
            display.center(17,hw.hw.mac);
            snprintf(tmp,sizeof(tmp),"ID %08lX",(unsigned long)db.me.id);
            display.center(33,tmp);
            display.footer(eventMode ? "Event edition" : "Practice edition");
        }
        break;
    default:
        break;
    }
}

const Screen& Badge::render() {
    Screen& s = display;
    s.clear();
    if (usb.pending!=Idle || usb.type) studioDraw();
    else if (items(page) || page == Cards) drawMenu();
    else switch (page) {
    case Boot: case Tagline: drawHome(); break;
    case Extras: lab.draw(s); break;
    case Playing: game.draw(s, db); break;
    case Quest: drawQuest(); break;
    case Factory: drawFactory(); break;
    case Beacon: drawBeacon(); break;
    case Swap: case Nearby: case Announcements: case LinkMeter: case IrBench: case Bus: case Bridge:
    case Logic: case Clock: case Codec: case Health: drawTool(); break;
    default: drawDetails(); break;
    }
    if (toastText[0] && !due(now, noticeEnd) && page != Sleep) {
        s.box(0, 52, 128, 12);
        s.center(55, toastText, 1, false);
    }
    fresh = false;
    return display;
}

void Badge::leds(uint32_t* values) const {
    uint32_t p[3]{};
    int gain = gains[db.led];
    if (page == Extras) p[0] = p[1] = p[2] = lab.light();
    else if (page == Factory) {
        p[(now / 450) % 3] = 0xff0000 >> (8 * ((now / 1350) % 3));
        gain = 28;
    } else if (page == Playing) game.lights(p, db);
    else if (page == Quest && questIndex == 5 && !(db.solved & 32)) {
        if (morse()) p[0] = p[1] = p[2] = 0xffa830;
    } else if (!due(now, solveFlash) || (page == Swap && swap.complete())) {
        p[0] = p[1] = p[2] = 0x00ff33;
    } else if (page == Nearby && !due(now, nearPulse)) p[1] = 0x4080ff;
    else if (page == Boot) {
        p[0] = 0xff2e17;
        p[1] = 0xffc679;
        p[2] = 0x00aaff;
    } else if (page != Sleep) {
        if (db.effects == 1) gain = gain * (12 + abs(int((now / 18) % 100) - 50)) / 62;
        if (db.effects == 2) p[now / 320 % 3] = colours[db.me.team];
        else p[0] = p[1] = p[2] = colours[db.me.team];
    }
    if (db.profile.power==2) gain=std::min(gain,4);
    if (low) gain = std::min(gain, 4);
    if (dim || page == Sleep) gain = 0;
    for (int i = 0; i < 3; ++i) {
        values[i] = 0;
        for (int shift = 0; shift <= 16; shift += 8) {
            values[i] |= ((((p[i] >> shift) & 255) * unsigned(gain)) / 255) << shift;
        }
    }
}
}  // namespace sent
