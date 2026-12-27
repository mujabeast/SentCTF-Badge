#pragma once
#include "core/types.h"
#include <memory>
#include "core/screen.h"
#include "net/exchange.h"
#include "apps/games.h"
#include "apps/suite.h"

namespace sent {

enum Page : uint8_t {
    Boot, Tagline, Main, Social, Swap, Cards, Detail, Delete, Export, Nearby, Messages,
    Announcements, Medals, MyQr, Quests, Quest, Games, Playing, Tools, LinkMeter,
    IrBench, Bus, Bridge, Logic, Clock, Codec, Health, Setup, EditName, Reset, Confirm,
    About, Factory, Beacon, Sleep, Extras, Count
};

enum class Output : uint8_t { Csv, Vcard, None };
constexpr const char* awards[] = {
    "First hello", "Meet 10", "Meet 25", "Meet 50", "All 4 teams",
    "Meet organiser", "Meet sponsor", "First solve", "All solves", "Win 3 games"
};

class Badge {
    Platform& hw;
    Screen display;
    Data db;
    Flags flags;
    Game game;
    Suite lab{hw};
    Exchange swap;
    Page page = Boot;
    Page selectedFrom = Main;
    Radio mode = Radio::Off;
    uint32_t now = 0, entered = 0, activity = 0, noticeEnd = 0, bootId = 1, rng = 1;
    uint32_t nextSend = 0, nextAction = 0, lastIr = 0;
    uint32_t dirtyDue = 0, lowSince = 0, solveFlash = 0, nearPulse = 0;
    uint32_t countAir = 0, irCounter = 0, pendingIr = 0, pendingAt = 0;
    uint32_t self = 0, nextBucket = 0, msgUntil = 0;
    uint32_t packetCount = 0, pongCount = 0, roundTrip = 0, lastPing = 0;
    uint32_t spectrum[22]{};
    struct NearbyEntry {
        uint32_t id = 0, seen = 0;
        int signal = -127;
        uint8_t team = 0;
    } peers[48];
    char toastText[22]{}, banner[22]{}, editing[shortName]{};
    bool low = false, awaitingApproval = false, irSent = false;
    bool dirty = false, dim = false, fresh = true, eventMode = false, beaconMode = false;
    bool didSave = false, startedHeld = false, scoped = false, rawGate = false;
    bool visualOK = false, usbOK = false, irOK = false;
    int pos[Count]{}, letter = 0, offset = 0, idx = 0, blueStep = 0;
    int questIndex = 0, codeStep = 0, lastOp = 0, exportAt = 0, irStep = 0;
    int factoryKeys = 0, beaconMsg = 0, beaconTab = 0;
    uint32_t pendingPong = 0, pongAt = 0, pongValue = 0;
    Output exportKind = Output::None;
    uint32_t exportUntil = 0;
    enum Approval : uint8_t { Idle, Open, Config, Art, ReadBook, Remove, Clear, Restore, Flash, Legacy };
    struct Session {
        Approval pending=Idle;
        bool unlocked=false, book=false, upgrading=false, targetFound=false;
        uint32_t until=0, asked=0, request=0, offset=0, total=0, check=0, crc=~0u, targetPos=0, index=0;
        char type=0, legacy[80]{};
        Profile staged;
        std::unique_ptr<Picture> art;
    } usb;
    std::unique_ptr<Picture> art;
    PublicFields cardText;
    int linkSlot=0, detailRow=0, secret=0, reaction=0, presses=0;
    uint32_t reactionAt=0, lastPress=0, homeAt=0, lastAwards=0;
    bool gameOver=false;
    void studioCommand(const char* input);
    void studioKey(Key key);
    void studioDraw();
    void studioReply(const char* state,const char* data="");
    void studioAsk(Approval reason);
    void studioAbort();
    bool clearContacts(int at);
    bool playerReset();
    void readPicture();
    void react(int action);
    void drawFace();
    void drawContact();
    void drawQr(const Card&,int slot,const char* value);
    void cycleLink(int dir);
    bool saverOn() const;
    void drawHome();
    void drawMenu();
    void drawDetails();
    void drawTool();
    void drawQuest();
    void drawFactory();
    void drawBeacon();
    int items(Page p) const;
    void menuItem(int index, char* label, char* value) const;
    void choose();
    void parent();
    void change(Page dest);
    void selectRadio(Radio radio);
    void mark();
    void tell(const char* message, uint32_t time = 1400);
    void defaultProfile();
    void puzzleKey(Key key);
    void solve(int i);
    void emitExport();
    void factoryStatus(char* dst, size_t n) const;
    void onBoot(bool testing);
    void radioTick();
    void activityTick();
    int nearbyCount(int* rssi = nullptr) const;
    int nextRandom();
    void home();
    void startGame(GameId id);
    void setFromUsb(const char* arg);
    void exportBegin(Output fmt);
    void profileEdit(Key button);
    bool morse() const;
    bool factoryPass() const;
    void printInfo();
public:
    explicit Badge(Platform& platform) : hw(platform) {}
    void begin(uint32_t ms, uint32_t seed, uint32_t id, bool testing = false, bool beacon = false);
    void tick(uint32_t ms);
    void key(Key button, uint32_t ms);
    void receive(const Packet& p, const Peer& peer, uint32_t ms);
    void optical(uint32_t word, uint32_t ms);
    void blue(uint32_t token, uint8_t team, int dbm, uint32_t ms);
    void note(const char* text, uint32_t ms);
    void line(const char* input, Port port, uint32_t ms);
    void leds(uint32_t* rgb) const;
    const Screen& render();
    bool save();
    void recoverPanel() {
        if (db.profile.panel) db.profile.panel=3-db.profile.panel;
#if defined(SENT_WOKWI) || defined(SENT_SSD1306)
        else db.profile.panel=2;
#else
        else db.profile.panel=1;
#endif
        mark();
        save();
    }
    void studioClose();
    bool studioActive() const { return usb.unlocked || usb.pending!=Idle; }
    uint32_t screenPeriod() const;
#ifdef SENT_WEB
    bool webPreview(const uint8_t* source,int length) {
        if (length==sizeof(Profile)) {
            Profile p;
            memcpy(&p,source,sizeof(p));
            if (!p.valid()) return false;
            p.apply(db);
            hw.store(db);
        } else {
            if (length<1052 || length>int(sizeof(Picture))) return false;
            auto next=std::make_unique<Picture>();
            memcpy(next.get(),source,length);
            if (!next->valid() || next->size()!=size_t(length)) return false;
            hw.record(pictureId,next.get(),sizeof(Picture),true);
            art=std::move(next);
        }
        home();
        activity=now;
        reaction=0;
        return true;
    }
#endif
    bool needsDraw() const { return fresh; }
    bool asleep() const { return page == Sleep; }
    bool repeat() const;
    bool isBridge() const { return page == Bridge && rawGate; }
    bool isTesting() const { return page == Factory; }
    uint8_t contrast() const { return dim ? 4 : low || db.profile.power==2 ? std::min<uint8_t>(44,contrasts[db.contrast]) : contrasts[db.contrast]; }
    bool isBeacon() const { return beaconMode; }
    Page current() const { return page; }
    Radio radio() const { return page == Extras ? lab.mode : mode; }
    void lampBoot(uint32_t ms) {
        change(Extras);
        lab.open(false,db,ms);
        lab.companion();
    }
    Suite& toolsLab() { return lab; }
    const Data& data() const { return db; }
    int selection() const { return page==Extras ? lab.selection() : pos[page]; }
    bool eventActive() const { return eventMode; }
    const Exchange& pairing() const { return swap; }
};
}  // namespace sent
