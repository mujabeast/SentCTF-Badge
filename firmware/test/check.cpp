#include "core/types.h"
#include "core/screen.h"
#include "apps/portal.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace sent;

void foundation() {
    assert(crc32("123456789", 9) == 0xcbf43926);
    assert(due(5, UINT32_MAX - 4));
    assert(!due(UINT32_MAX - 10, 50));
    Buttons buttons;
    buttons.reset(8);
    assert(buttons.poll(8, 0) == None);
    assert(buttons.poll(0, 20) == None);
    assert(buttons.poll(0, 42) == None);
    assert(buttons.poll(1, 60) == None);
    assert(buttons.poll(1, 85) == Up);
    assert(buttons.poll(1, 540) == Up);
    assert(buttons.poll(4, 550) == None);
    assert(buttons.poll(4, 573) == None);
    assert(buttons.poll(4, 1490) == Home);
    assert(buttons.poll(0, 1500) == None);
    assert(buttons.poll(0, 1530) == None);
    assert(buttons.poll(4, 1600) == None);
    assert(buttons.poll(4, 1630) == None);
    assert(buttons.poll(0, 1660) == None);
    assert(buttons.poll(0, 1685) == Back);
    for (unsigned k = 1; k <= unsigned(Ir::Test); ++k) {
        for (uint32_t v = 0; v <= irMask; v += 11017) {
            uint32_t raw = irWord(Ir(k), v), got = 0;
            Ir kind{};
            assert(readIr(raw, kind, got) && Ir(k) == kind && got == v);
            for (int b = 0; b < 32; ++b) assert(!readIr(raw ^ (1u << b), kind, got));
        }
    }
    Data db;
    db.me.id = 800;
    copyText(db.me.name, "Mujabeast");
    copyText(db.me.link, "https://sentctf.test");
    assert(db.valid());
    Card incoming = db.me;
    assert(db.put(incoming) == -1);
    for (int i = 0; i < maxCards; ++i) {
        incoming.id = i + 1;
        incoming.team = i % 4;
        assert(db.put(incoming) == i);
    }
    assert(db.valid() && db.used == 512 && db.teamsMet() == 15);
    assert(db.put(incoming) == 511 && db.used == 512);
    incoming.id = 700;
    assert(db.put(incoming) == -1);
    db.erase(98);
    assert(db.find(99) == -1 && db.find(100) == 98);
    assert(db.put(incoming) == 511);
    Packet out, in;
    out.kind = Kind::Card;
    out.from = 0x1234;
    out.to = 0x832a;
    out.card = incoming;
    uint8_t data[wireBytes];
    encodePacket(out, data);
    assert(decodePacket(data, wireBytes, in));
    assert(in.card.id == incoming.id && !strcmp(in.card.link, incoming.link));
    for (int i = 0; i < wireBytes; ++i) {
        data[i] ^= 0x80;
        assert(!decodePacket(data, wireBytes, in));
        data[i] ^= 0x80;
    }
    assert(!decodePacket(data, wireBytes - 1, in));
    memset(out.card.name, 'X', sizeof(out.card.name));
    encodePacket(out, data);
    assert(!decodePacket(data, wireBytes, in));
    assert(!isName("=SUM(1)"));
    assert(!isLink("http://example.com"));
    Screen screen;
    screen.dot(-2, 72);
    screen.qr("https://s.test/a");
    int light = 0;
    for (uint8_t byte : screen.data) light += bits(byte);
    assert(light >= 1500 && light <= 3800);
    puts("PASS: debounce + holds, timer wrap, QR, 512 contacts, IR CRC and wire rejection");
}

#include "apps/games.h"
#include "fake.h"

void gameTests() {
    Game a, b;
    Fake hwA, hwB;
    Data da, db;
    Screen screen;
    auto route = [](Fake& src, Game& target, Data& saved, uint32_t ms, uint32_t who) {
        while (!src.light.empty()) {
            Ir op;
            uint32_t value;
            assert(readIr(src.light.front(), op, value));
            src.light.pop_front();
            target.infrared(op, value, saved, ms, who);
        }
    };
    for (int i = 0; i < GamesTotal; ++i) {
        a.begin(GameId(i), 0, 100 + i);
        a.draw(screen, da);
        a.input(Ok, da, 20);
        for (int t = 20; t < 25000; t += 40) {
            a.tick(da, hwA, t, 11);
            screen.clear();
            a.draw(screen, da);
            if (t % 13 == 0) a.input(Key(t / 13 % 4), da, t);
        }
    }
    hwA.light.clear();
    for (auto id : {Duel, Rps}) {
        a.begin(id, 0, 12);
        b.begin(id, 0, 603);
        a.input(Ok, da, 0);
        b.input(Ok, db, 0);
        if (id == Rps) {
            a.input(Down, da, 30);
            a.input(Ok, da, 100);
            b.input(Ok, db, 100);
        }
        for (uint32_t t = 100; t < 3500; t += 50) {
            if (id == Duel && t < 3000 && t % 1000 == 100) a.input(Ok, da, t);
            a.tick(da, hwA, t, 100);
            b.tick(db, hwB, t, 200);
            route(hwA, b, db, t, 200);
            route(hwB, a, da, t, 100);
        }
        assert(a.won() && !b.won() && !b.running());
    }
    a.begin(Tag, 0, 222);
    b.begin(Tag, 0, 42);
    a.input(Ok, da, 60);
    b.input(Ok, db, 60);
    a.input(Up, da, 80);
    a.input(Ok, da, 120);
    hwA.air.clear();
    a.tick(da, hwA, 140, 11);
    assert(!hwA.air.empty());
    for (const auto& pkt : hwA.air) b.spark(pkt, 22, 160);
    b.tick(db, hwB, 500, 22);
    assert(b.caught() && !hwB.air.empty());
    for (const auto& pkt : hwB.air) {
        a.spark(pkt, 11, 520);
        a.spark(pkt, 11, 550);
    }
    a.input(Down, da, 600);
    a.draw(screen, da);
    assert(a.points() == 1);
    puts("PASS: 8 game render loops, IR Duel, Rock Paper Claw, Spark Tag transfer");
}

#include "net/exchange.h"

void pairTest() {
    Exchange a, b;
    Fake left, right;
    left.db.me.id = 1001;
    right.db.me.id = 2002;
    copyText(left.db.me.name, "Mujabeast");
    copyText(right.db.me.name, "Pucaru");
    a.begin(0, 801);
    b.begin(0, 902);
    int n = 0;
    int exposed = 0;
    auto route = [&](Fake& from, Exchange& dest, Fake& hw, int t, int side) {
        while (!from.light.empty()) {
            Ir op;
            uint32_t v;
            assert(readIr(from.light.front(), op, v));
            from.light.pop_front();
            dest.light(v, t);
        }
        while (!from.air.empty()) {
            Packet p = from.air.front();
            from.air.pop_front();
            if (p.kind == Kind::Card) ++exposed;
            if ((++n) % 4 == 0) continue;
            uint8_t bytes[wireBytes];
            encodePacket(p, bytes);
            Packet got;
            assert(decodePacket(bytes, wireBytes, got));
            Peer peer{};
            peer.addr[5] = side;
            dest.receive(got, peer, t, hw.db);
        }
    };
    a.confirm();
    assert(!a.confirmed());
    for (int t = 0; t < 14000; t += 50) {
        a.tick(left, t, left.db.me);
        b.tick(right, t, right.db.me);
        route(left, b, right, t, 1);
        route(right, a, left, t, 2);
        if (t == 3500) {
            assert(a.matched() && b.matched() && a.code() == b.code());
            a.confirm();
        }
        if (t == 6300) {
            assert(!exposed && !left.db.used && !right.db.used);
            b.confirm();
        }
    }
    assert(a.complete() && b.complete());
    assert(left.db.used == 1 && right.db.used == 1);
    assert(!strcmp(left.db.contacts[0].name, "Pucaru"));
    assert(!strcmp(right.db.contacts[0].name, "Mujabeast"));
    a.begin(0, 12);
    a.tick(left, 46000, left.db.me);
    assert(a.failed());
    puts("PASS: optical pairing + dual consent, dropped frames, expiry, no duplicates");
}

#include "core/badge.h"
#include <random>

struct Rig {
    Fake hw;
    Badge badge{hw};
    uint32_t ms = 0;
    explicit Rig(bool testing = false, bool beacon = false, bool start = true) {
        hw.hw.oled = hw.hw.irRx = hw.hw.irTx = hw.hw.pixels = hw.hw.disk = true;
        hw.hw.percent = 82;
        hw.hw.millivolts = 3920;
        if (start) boot(testing, beacon);
    }
    void boot(bool testing = false, bool beacon = false) {
        badge.begin(ms, 0x345, 0x483214, testing, beacon);
        tick(1700);
    }
    void tick(unsigned dt = 25) {
        ms += dt;
        badge.tick(ms);
        badge.render();
        uint32_t color[3];
        badge.leds(color);
    }
    void tap(Key key) {
        badge.key(key, ms);
        tick(70);
    }
    void serial(const char* text, Port port = Port::Usb) {
        badge.line(text, port, ms);
        tick();
    }
    void select(int index) {
        for (int i = 0; i < 20 && badge.selection() != index; ++i) tap(Down);
        assert(badge.selection() == index);
        tap(Ok);
    }
    void open(int section, int index) {
        tap(Home);
        assert(badge.current() == Tagline);
        tap(Ok);
        select(section);
        select(index);
    }
};

void challengeTests() {
    Rig b(false, false, false);
    for (int i = 0; i < 3; ++i) {
        Card c;
        c.id = i + 5;
        c.team = i;
        copyText(c.name, "guest");
        assert(b.hw.db.put(c) == i);
    }
    b.hw.db.me.id = 99;
    copyText(b.hw.db.me.name, "Lion");
    b.hw.saved = true;
    b.boot();
    for (int i = 0; i < challengeCount; ++i) {
        b.open(1, i);
        assert(b.badge.current() == Quest);
        switch (i) {
        case 0:
            for (auto k : {Up, Down, Up, Down, Ok, Back, Ok, Back}) b.tap(k);
            break;
        case 1:
            b.serial("answer DOG");
            assert(!(b.badge.data().solved & 2));
            b.serial("zoo", Port::Uart);
            b.serial("answer DOG", Port::Uart);
            break;
        case 2:
            b.serial("callsign wrong");
            assert(!(b.badge.data().solved & 4));
            b.serial("callsign star");
            break;
        case 3: {
            Rig station(false, true);
            assert(!station.hw.light.empty());
            b.badge.optical(station.hw.light.front(), b.ms);
            station.hw.light.clear();
            b.tap(Ok);
            assert(!b.hw.light.empty());
            station.badge.optical(b.hw.light.front(), station.ms);
            station.tick(140);
            assert(!station.hw.light.empty());
            b.badge.optical(station.hw.light.front(), b.ms);
            break;
        }
        case 4:
            assert(b.hw.mode == Radio::Blue);
            b.badge.note("S", b.ms);
            b.badge.note("KY", b.ms);
            assert(b.hw.mode == Radio::Off);
            break;
        case 5:
            b.serial("morse SUN");
            break;
        case 6:
            b.serial("postcard LEAF");
            break;
        case 7:
            b.hw.hw.token = true;
            b.tick(1300);
            break;
        case 8:
            assert(b.hw.mode == Radio::Trail);
            b.hw.hw.webSolved = true;
            b.tick();
            assert(b.hw.mode == Radio::Off);
            break;
        case 9:
            assert(bits(b.badge.data().teamsMet()) == 3);
            break;
        }
        b.tick();
        assert(b.badge.data().solved == (1 << (i + 1)) - 1);
    }
    assert(b.hw.db.solved == 1023);
    b.hw.output.clear();
    b.serial("contacts export csv");
    assert(b.hw.output.find("guest") == std::string::npos);
    b.tap(Back);
    assert(b.hw.output.find("BEGIN CSV") == std::string::npos);
    b.serial("contacts export vcf");
    b.tap(Ok);
    for (int i = 0; i < 10; ++i) b.tick();
    assert(b.hw.output.find("BEGIN:VCARD") != std::string::npos);
    assert(b.hw.output.find("END CARDS") != std::string::npos);
    b.open(5, 11);
    b.tap(Ok);
    b.tap(Back);
    assert(b.badge.data().used == 3);
    b.open(5, 11);
    b.tap(Ok);
    b.tap(Up);
    assert(!b.badge.data().used && !b.hw.db.used && !b.hw.db.solved);
    puts("PASS: 10 complete challenge flows, beacon response, cancel/allow exports, reset");
}

void platformTests() {
    Rig b;
    b.serial("set name Pucaru");
    b.serial("set team 2");
    b.serial("set role 1");
    b.serial("set link https://tiny.test/club");
    assert(!strcmp(b.hw.db.me.name, "Pucaru") && b.hw.db.me.team == 2);
    b.serial("set team 4");
    assert(b.hw.db.me.team == 2);
    b.serial("crc 123456789");
    assert(b.hw.output.find("CBF43926") != std::string::npos);
    b.open(0, 2);
    assert(b.hw.mode == Radio::Nearby);
    b.badge.blue(111, 2, -52, b.ms);
    b.tick();
    b.tap(Back);
    assert(b.hw.mode == Radio::Off);
    b.open(3, 4);
    assert(!b.hw.bridged);
    b.tap(Ok);
    assert(b.hw.bridged);
    b.tap(Home);
    assert(!b.hw.bridged);
    b.tick(305000);
    assert(b.hw.asleep);
    Rig c;
    c.hw.hw.percent = 2;
    c.hw.hw.millivolts = 3220;
    c.tick();
    c.tick(13000);
    assert(c.hw.asleep);
    Rig test(true);
    std::string pack = "event ";
    for (int i = 0; i < 10; ++i) {
        if (i) pack += ',';
        pack += "SCTF{fixture_" + std::to_string(i) + "}";
    }
    test.serial("event SCTF{invalid}");
    assert(!test.hw.realEvent);
    test.serial(pack.c_str());
    assert(test.hw.realEvent && test.badge.eventActive());
    test.hw.output.clear();
    test.serial("info");
    char expected[24];
    snprintf(expected, sizeof(expected), "pack=%08lX", (unsigned long)crc32(&test.hw.eventFlags, sizeof(Flags)));
    assert(test.hw.output.find("install=1") != std::string::npos);
    assert(test.hw.output.find(expected) != std::string::npos && test.hw.output.find("event=1") != std::string::npos);
    printf("INFO pack check %s\n", expected);
    Rig other;
    other.serial("test");
    other.serial(pack.c_str());
    assert(!other.hw.realEvent);
    test.tick(2600);
    for (auto k : {Up, Down, Back, Ok}) test.tap(k);
    assert(test.hw.output.find("TEST PASS") == std::string::npos);
    test.tap(Ok);
    test.badge.optical(irWord(Ir::Test, fixtureId), test.ms);
    test.serial("test");
    assert(test.hw.output.find("TEST PASS") != std::string::npos);
    puts("PASS: settings, BLE lifecycle, bridge exit, sleep, battery, factory and provisioning gates");
}

#include "core/pulses.h"
#include "core/records.h"

void recordTests() {
    Data db;
    db.me.id = 100;
    copyText(db.me.name, "Pucaru");
    const auto first = records::header(db, UINT32_MAX);
    Card person;
    person.id = 202;
    copyText(person.name, "Lion");
    assert(db.put(person) == 0);
    const auto second = records::header(db, 0);
    records::Header heads[2]{first, second};
    bool ok[2]{true, true};
    assert(records::body(second, db));
    assert(records::recover(heads, ok, [](int, const records::Header&) { return true; }) == 1);
    for (size_t size = 0; size < sizeof(second) + second.size; ++size) {
        ok[1] = records::check(second, size);
        assert(!ok[1]);
        assert(records::recover(heads, ok, [](int, const records::Header&) { return true; }) == 0);
    }
    ok[1] = records::check(second, sizeof(second) + second.size);
    assert(ok[1]);
    heads[1].generation++;
    assert(!records::check(heads[1], sizeof(second) + second.size));
    heads[1] = second;
    copyText(db.contacts[0].name, "Damaged");
    assert(!records::body(second, db));
    assert(records::recover(heads, ok, [&](int slot, const records::Header& h) {
        return slot == 0 || records::body(h, db);
    }) == 0);
    assert(records::recover(heads, ok, [](int, const records::Header&) { return false; }) == -1);
    Rig b(true);
    b.serial("set id 87321");
    b.serial("set name Runner");
    b.tap(Home);
    b.open(5, 11);
    b.tap(Ok);
    b.tap(Up);
    assert(b.hw.db.me.id == 87321 && strcmp(b.hw.db.me.name, "Runner"));
    b.serial("test");
    b.serial("set id 99999");
    assert(b.hw.db.me.id == 87321);
    puts("PASS: interrupted writes, corrupt payload and header, generation wrap, reset keeps ID");
}

void pulseTests() {
    Burst train[burstCount];
    std::mt19937 random(36);
    for (int i = 0; i < 4096; ++i) {
        const auto word = irWord(Ir(1 + i % 11), random());
        makePulseTrain(word, train);
        for (Burst& item : train) {
            item.mark += int(random() % 301) - 150;
            if (item.space > 200) item.space += int(random() % 301) - 150;
        }
        uint32_t received;
        assert(parsePulseTrain(train, burstCount, received) && received == word);
        train[17].space = 1050;
        assert(!parsePulseTrain(train, burstCount, received));
        assert(!parsePulseTrain(train, 32, received));
    }
    puts("PASS: 4096 synthetic IR timing samples and malformed pulse rejection");
}

void soak() {
    Rig t;
    std::mt19937 dice(103);
    for (int i = 0; i < 22000; ++i) {
        t.tap(Key(dice() % 5));
        if (i % 5 == 0) t.badge.optical(dice(), t.ms);
        if (i % 37 == 0) t.serial("info");
        if (t.badge.asleep()) t.tap(Ok);
        assert(t.badge.data().valid());
    }
    printf("PASS: 22000 menu steps. State %zu bytes; badge core %zu bytes.\n", sizeof(Data), sizeof(Badge));
}

// Known synthetic vectors exercise the math only; they are not hardware readings.
void motionTests() {
    Motion m;
    int8_t iq[128];
    memset(iq,20,sizeof(iq));
    for (unsigned ms=0;ms<=6500;ms+=50) m.add(iq,ms,5);
    assert(m.ready && !m.total && !m.intensity);
    memset(iq,40,sizeof(iq));
    m.add(iq,6550,5);
    assert(m.intensity==0); // Common gain change, not motion.
    memset(iq+4,4,46);
    for (unsigned ms=6600;ms<7300;ms+=50) m.add(iq,ms,5);
    assert(m.total==1 && m.alarm && m.intensity<=100);
    for (unsigned ms=7300;ms<=12600;ms+=50) m.add(iq,ms,5);
    assert(!m.alarm && m.total==1 && !m.live(14000));
    m.add(iq,14000,5);
    assert(!m.ready && m.total==1);
    puts("PASS: synthetic LLTF vectors, gain, calibration, hysteresis, stale-link suppression");
}
void consumerIRTests() {
    uint16_t nec[67]={9000,4500};
    for (int j=0;j<32;++j) {
        nec[2+j*2]=560;
        nec[3+j*2]=((0xcb34ed12u>>j)&1)?1690:560;
    }
    nec[66]=560;
    Capture c;
    assert(!c.decode(nec,65));
    assert(!c.decode(nec,0));
    assert(c.decode(nec,67) && c.protocol==Capture::NEC && c.command==52 && c.address==18);
    nec[0]=4500;
    assert(c.decode(nec,67) && c.protocol==Capture::Samsung);
    nec[0]=9000;
    uint16_t sony[25]={2400};
    for (int i=1;i<25;++i) sony[i]=600;
    sony[2]=1200;
    assert(c.decode(sony,25) && c.protocol==Capture::Sony && c.command==1 && c.bits==12);
    for (bool rc6:{false,true}) {
        std::vector<uint16_t> pulses;
        if (rc6) pulses={2666,889};
        auto append=[&](bool mark,int us) {
            if (pulses.empty() && !mark) return;
            if (mark==bool(pulses.size()%2)) pulses.back()+=us;
            else pulses.push_back(us);
        };
        int bits=rc6?21:14;
        uint32_t data=rc6?0x101234:0x3000|(18<<6)|52;
        for (int i=0;i<bits;++i) {
            bool high=((data>>(bits-1-i))&1)==rc6;
            int width=rc6?(i==4?888:444):889;
            append(high,width);
            append(!high,width);
        }
        if (!(pulses.size()&1)) pulses.pop_back();
        assert(c.decode(pulses.data(),int(pulses.size())) && c.protocol==(rc6?Capture::RC6:Capture::RC5));
        assert(c.command==52 && c.address==18);
    }
    Rig r;
    r.open(8,6);
    auto& lab=r.badge.toolsLab();
    lab.capture(nec,67,r.ms);
    r.tap(Ok);
    r.serial("ir export");
    assert(r.hw.output.find("IR NEC A=0012 C=0034")!=std::string::npos);
    r.open(9,2);
    lab.capture(nec,67,r.ms);
    r.tap(Ok);
    r.tap(Ok);
    r.serial("ir rename Lamp");
    r.serial("ir device Office");
    r.tap(Home);
    assert(!r.hw.labFiles[49].empty());
    r.open(9,1);
    r.tap(Ok);
    assert(r.hw.emitted==1);
    r.serial("ir bind up");
    r.serial("ir bind down");
    r.tap(Up);
    r.tap(Ok);
    r.tap(Up);
    r.tap(LongUp);
    assert(r.hw.emitted==1);
    r.serial("ir delete");
    r.tap(Ok);
    r.tap(Ok);
    assert(r.hw.emitted==1);
    r.open(9,2);
    uint16_t raw[]={3400,2100,350,450,350,450,350,450,350,450,350};
    lab.capture(raw,11,r.ms);
    r.tap(Ok);
    r.tap(Ok);
    int writes=r.hw.writes;
    lab.capture(raw,11,r.ms);
    r.tap(Ok);
    r.tap(Ok);
    assert(r.hw.writes==writes+1);
    puts("PASS: NEC/Sony/Samsung/RC5/RC6, raw double capture, reject truncation, export, learn, replay, delete");
}

void portalTests() {
    using portal::Response;
    auto parse=[](const char* raw) {
        portal::Request request;
        Response current=Response::Waiting;
        while (*raw && current==Response::Waiting) current=request.feed(*raw++);
        return current;
    };
    assert(parse("GET / HTTP/1.1\r\nHost: 192.168.4.1\r\n\r\n")==Response::Page);
    assert(parse("HEAD / HTTP/1.1\r\nhost: 192.168.4.1:80\r\n\r\n")==Response::Head);
    assert(parse("GET / HTTP/1.1\r\nHost: guest.test\r\n\r\n")==Response::Redirect);
    assert(parse("GET /check HTTP/1.1\r\nHost: 192.168.4.1\r\n\r\n")==Response::Redirect);
    assert(parse("POST / HTTP/1.1\r\n")==Response::Reject);
    assert(parse("GET / HTTP/1.1\r\n")==Response::Waiting);
    assert(parse(std::string(4097,'x').c_str())==Response::Reject);
    uint8_t query[64]={7,8,1,0,0,1,0,0,0,0,0,0,4,'t','e','s','t',0,0,1,0,1};
    for (size_t i=0;i<22;++i) assert(!portal::dnsReply(query,i,sizeof(query)));
    assert(!portal::dnsReply(query,22,22));
    query[12]=64;
    assert(!portal::dnsReply(query,22,sizeof(query)));
    query[12]=4;
    query[19]=28;
    assert(portal::dnsReply(query,22,sizeof(query))==22 && !query[7]);
    query[2]=1;
    query[19]=1;
    assert(portal::dnsReply(query,22,sizeof(query))==38);
    assert(query[7]==1 && query[34]==192 && query[35]==168 && query[36]==4 && query[37]==1);
    Rig badge;
    auto& hw=badge.hw;
    badge.open(8,7);
    assert(badge.badge.toolsLab().current()==Portal && hw.mode==Radio::Off);
    hw.success=false;
    badge.tap(Ok);
    assert(hw.mode==Radio::Off);
    hw.success=true;
    badge.tap(Ok);
    assert(hw.mode==Radio::Portal && hw.hw.apKey[0]);
    badge.tick(59000);
    badge.tap(Ok);
    assert(hw.mode==Radio::Portal);
    badge.tick(950);
    assert(hw.mode==Radio::Off && !hw.hw.apKey[0] && !hw.hw.apName[0]);
    badge.tap(Ok);
    badge.tap(Back);
    assert(hw.mode==Radio::Off && badge.badge.toolsLab().current()==Shelf);
    badge.tap(Ok);
    badge.tap(Ok);
    assert(hw.mode==Radio::Portal);
    badge.tap(Home);
    assert(hw.mode==Radio::Off && !hw.hw.apKey[0] && badge.badge.current()==Tagline);
    assert(hw.presses==0 && hw.air.empty() && !hw.hw.webSolved);
    puts("PASS: Lion Portal opt-in, start failure, expiry, key clearing, BACK/Home, HTTP and DNS");
}

void labTests() {
    Buttons buttons;
    buttons.reset(0);
    assert(buttons.poll(8,100,false,true)==None);
    assert(buttons.poll(8,130,false,true)==None);
    assert(buttons.poll(8,690,false,true)==LongOk);
    assert(buttons.poll(0,730,false,true)==None);
    assert(buttons.poll(0,760,false,true)==None);
    Rig r;
    auto& hw=r.hw;
    auto& lab=r.badge.toolsLab();
    auto first=r.badge.data().me.id;
    for (int cycle=0;cycle<12;++cycle) {
        for (int i=0;i<int(Shelf);++i) {
            if (i==Portal) r.open(8,7);
            else r.open(i>=7?9:8,i>=7?i-7:i);
            assert(r.badge.current()==Extras && lab.current()==Tool(i));
            r.tick(150);
            r.tap(Home);
            assert(hw.mode==Radio::Off && r.badge.current()==Tagline);
        }
    }
    assert(hw.writes==0 && hw.presses==0 && hw.stops>=60 && r.badge.data().me.id==first);
    hw.remote.usbReady=true;
    r.open(8,4);
    r.tap(Ok);
    r.tick(6000);
    assert(!hw.presses);
    r.tap(Ok);
    r.tick(3000);
    r.tap(Back);
    r.tick(6000);
    assert(!hw.presses);
    r.tap(Ok);
    r.tap(Ok);
    for (int i=0;i<140;++i) {
        r.tick(100);
        if (hw.presses) assert((hw.lastKey.code>=4 && hw.lastKey.code<=29) || hw.lastKey.code==44);
    }
    assert(hw.presses==int(strlen("unknown usb devices can type as you trust only your own hardware")));
    int old=hw.presses;
    r.open(9,5);
    r.serial("map 0 10 11 12 13 14 99");
    r.serial("map 0 37 38 4 2 3 24");
    r.tap(Ok);
    assert(hw.presses==old && hw.writes==1);
    r.tap(Home);
    r.open(9,5);
    r.serial("map export");
    assert(hw.output.find("map 0 37 38 4 2 3 24")!=std::string::npos);
    r.tap(Ok);
    r.tap(Up);
    assert(hw.lastKey.code==182);
    r.tap(LongOk);
    assert(hw.lastKey.code==226);
    r.open(9,0);
    hw.remote.connected=true;
    r.tap(Ok);
    r.tap(Down);
    assert(hw.lastKey.code==81);
    r.tap(Ok);
    r.tap(Ok);
    assert(hw.lastKey.code==15);
    r.tap(LongOk);
    old=hw.presses;
    r.tick(5100);
    assert(hw.presses==old+1);
    hw.remote.connected=false;
    r.tick();
    hw.remote.connected=true;
    r.tick(5200);
    assert(hw.presses==old+1);
    r.tap(Up);
    assert(hw.lastKey.code==82);
    r.open(9,3);
    r.tap(Down);
    r.tap(Ok);
    r.tap(Back);
    old=hw.presses;
    r.tick(3200);
    assert(old==hw.presses);
    r.tap(Ok);
    r.tick(3100);
    assert(hw.presses==old+1 && hw.lastKey.code==233);
    r.open(9,4);
    r.tap(LongDown);
    assert(hw.lastKey.code==234);
    r.open(8,3);
    assert(hw.mode==Radio::Survey);
    r.tap(Ok);
    assert(hw.mode==Radio::Off);
    r.tap(Ok);
    assert(hw.mode==Radio::Survey);
    r.open(8,2);
    hw.airLab.adverts=150;
    hw.airLab.bucket=1;
    r.tick(1000);
    assert(lab.light()==0xff1200);
    r.open(8,1);
    r.tap(Up);
    r.tap(Ok);
    assert(hw.mode==Radio::WireTx);
    r.tap(Ok);
    r.tap(Ok);
    for (int i=0;i<8;++i) r.tap(Ok);
    assert(hw.mode==Radio::WireRx);
    r.open(8,0);
    r.serial("wifi dummy|testonly");
    assert(hw.mode==Radio::Router && hw.output.find("testonly")==std::string::npos);
    hw.airLab.failed=true;
    r.tick();
    assert(hw.mode==Radio::Off);
    r.open(8,5);
    r.tap(Down);
    r.tap(Ok);
    assert(hw.mode==Radio::Appliance);
    r.tap(Home);
    assert(hw.mode==Radio::Off);
    puts("PASS: 14 lab/remote apps x12, holds, mapping persistence, USB safety, simulated reconnect, cancellation & radio lifecycle");
}
void studioTests() {
    Data original;
    original.me.id=91;
    copyText(original.me.name,"Past");
    copyText(original.me.link,"https://ntu.edu.sg");
    original.wins=15;
    Card card;
    card.id=103;
    copyText(card.name,"Peer");
    original.put(card);
    static_assert(records::legacy==88,"Check the old header boundary");
    Data old;
    auto raw=reinterpret_cast<uint8_t*>(&old);
    memcpy(raw,&original,records::legacy);
    memcpy(raw+records::legacy,original.contacts,sizeof(Card));
    records::Header head{modeId,1,4,records::legacy+sizeof(Card),0,0};
    head.crc=crc32(raw,head.size);
    head.headerCrc=crc32(&head,offsetof(records::Header,headerCrc));
    assert(records::check(head,head.size+sizeof(head)) && records::body(head,old));
    assert(old.wins==15 && old.used==1 && old.contacts[0].id==103 && old.profile.primary==5);
    Profile p=old.profile;
    p.share=255;
    for (auto& field:p.url) copyText(field,"https://example.com/this-is-a-long-url-that-does-not-fit-on-a-card");
    assert(!p.valid());
    PublicFields test;
    memset(test.text,'a',sizeof(test.text));
    assert(!test.valid());
    test=PublicFields{};
    Fake storage;
    for (int i=1;i<=512;++i) {
        card.id=1000+i;
        assert(storage.db.put(card)==i-1);
        snprintf(test.text,sizeof(test.text),"Card %d|||||||",i);
        assert(extra(storage,storage.db,i-1,test,true));
    }
    assert(storage.db.used==512 && storage.db.slots[511]==512);
    storage.db.erase(0);
    card.id=1600;
    assert(storage.db.put(card)==511 && storage.db.slots[511]==1);
    assert(!extra(storage,storage.db,511,test,false));
    assert(extra(storage,storage.db,510,test,false) && !strcmp(test.text,"Card 512|||||||"));
    Rig r;
    auto cmd=[&](std::string s) {
        r.hw.output.clear();
        r.serial(("S2 99 "+s).c_str());
        return r.hw.output;
    };
    assert(cmd("STAT")=="S2 99 ERR LOCKED\n");
    assert(cmd("OPEN")=="S2 99 WAIT\n");
    r.tick(31000);
    assert(!r.badge.studioActive());
    assert(cmd("OPEN")=="S2 99 WAIT\n");
    r.tick(250);
    r.tap(Ok);
    assert(cmd("BEGIN C 512 0")=="S2 99 OK\n");
    assert(cmd("PART 1 ff")=="S2 99 ERR OFFSET\n");
    assert(cmd("PART 0 ff")=="S2 99 OK 1\n");
    assert(cmd("END")=="S2 99 ERR SHORT\n");
    r.tick(16000);
    assert(!r.badge.studioActive());
    assert(cmd("OPEN")=="S2 99 WAIT\n");
    r.tick(250);
    r.tap(Ok);
    p=r.badge.data().profile;
    copyText(p.handle,"Cover");
    std::string wire;
    char pair[3];
    for (size_t i=0;i<sizeof(p);i++) {
        snprintf(pair,sizeof(pair),"%02x",reinterpret_cast<const uint8_t*>(&p)[i]);
        wire+=pair;
    }
    auto send=[&](uint32_t hash){
        assert(cmd("BEGIN C 512 "+std::to_string(hash))=="S2 99 OK\n");
        for (int i=0;i<4;i++) {
            assert(cmd("PART "+std::to_string(i*128)+" "+wire.substr(256*i,256)).find("99 OK")!=std::string::npos);
        }
        return cmd("END");
    };
    assert(send(0)=="S2 99 ERR INVALID\n");
    assert(send(crc32(&p,sizeof(p)))=="S2 99 WAIT\n");
    r.tick(250);
    r.hw.success=false;
    r.tap(Ok);
    assert(r.hw.output.find("ERR STORAGE")!=std::string::npos && strcmp(r.badge.data().me.name,"Cover"));
    r.hw.success=true;
    assert(send(crc32(&p,sizeof(p)))=="S2 99 WAIT\n");
    r.tick(250);
    r.tap(Ok);
    assert(!strcmp(r.hw.db.me.name,"Cover"));
    r.tap(Up);
    assert(!r.badge.studioActive());
    assert(cmd("STAT")=="S2 99 ERR HOME\n");
    puts("PASS: v1 state migration, 512 extended cards, USB gates, interruption, checksum, rollback");
}

#ifdef SENT_PLAYER
// Host-only update sink; no actual ESP32 partition or bootloader is involved.
void updateTests() {
    Rig r;
    auto cmd = [&](const std::string& s) {
        r.hw.output.clear();
        r.serial(("S2 41 " + s).c_str());
        return r.hw.output;
    };
    const std::string ok="S2 41 OK\n", wait="S2 41 WAIT\n", err="S2 41 ERR ";
    auto press = [&](Key key) {
        r.tick(250);
        r.hw.output.clear();
        r.tap(key);
        return r.hw.output;
    };
    r.serial("info");
    assert(r.hw.output.find("handle=")==std::string::npos);
    assert(cmd("OPEN")==wait && press(Ok)==ok);
    assert(cmd("BOOK")==wait && press(Ok)==ok);
    assert(cmd("BOOK")==wait && press(Back)==err+"DENIED\n");
    assert(cmd("CLEAR")==err+"REQUEST\n");
    assert(cmd("OPEN")==wait && press(Back)==err+"DENIED\n");
    assert(cmd("STAT")==err+"LOCKED\n");
    assert(cmd("OPEN")==wait && press(Ok)==ok);
    assert(cmd("BEGIN F 65535 0")==err+"SIZE\n");
    assert(cmd("BEGIN F 3342337 0")==err+"SIZE\n");
    const std::string begin="BEGIN F 65536 ";
    std::vector<uint8_t> bytes(65536,0);
    bytes[0]=0xe9;
    bytes[1]=6;
    bytes[12]=9;
    bytes[32]=0x32;
    bytes[33]=0x54;
    bytes[34]=0xcd;
    bytes[35]=0xab;
    auto hash = [&]() { return std::to_string(crc32(bytes.data(),bytes.size())); };
    auto chunk = [&](unsigned pos) {
        std::string payload="PART "+std::to_string(pos)+" ";
        const char hex[]="0123456789abcdef";
        for (unsigned i=pos; i<pos+128; ++i) {
            payload+=hex[bytes[i]>>4];
            payload+=hex[bytes[i]&15];
        }
        return cmd(payload);
    };
    auto start = [&](const std::string& checksum) {
        assert(cmd(begin+checksum)==wait && !r.hw.staging);
        assert(press(Ok)==ok && r.hw.staging);
    };
    auto full = [&](const std::string& checksum) {
        start(checksum);
        for (unsigned i=0; i<bytes.size(); i+=128) {
            assert(chunk(i)=="S2 41 OK "+std::to_string(i+128)+"\n");
        }
        return cmd("END");
    };
    r.hw.hw.percent=6;
    r.tick();
    assert(cmd(begin+hash())==err+"POWER\n");
    r.hw.hw.percent=40;
    r.tick();
    assert(cmd(begin+hash())==wait && press(Back)==err+"DENIED\n" && !r.hw.staging);
    start(hash());
    assert(chunk(0)=="S2 41 OK 128\n");
    assert(cmd("END")==err+"SHORT\n");
    assert(cmd("ABORT")==ok && !r.hw.staging);
    start(hash());
    r.badge.studioClose();
    assert(!r.hw.staging && !r.hw.committed && !r.badge.studioActive());
    assert(cmd("OPEN")==wait && press(Ok)==ok);
    start(hash());
    r.tick(16000);
    assert(!r.hw.staging && !r.hw.committed);
    assert(cmd("OPEN")==wait && press(Ok)==ok);
    start(hash());
    bytes[12]=0;
    assert(chunk(0)==err+"IMAGE\n" && !r.hw.staging);
    bytes[12]=9;
    start(hash());
    r.hw.failWrite=true;
    assert(chunk(0)==err+"WRITE\n" && !r.hw.staging);
    r.hw.failWrite=false;
    start(hash());
    r.hw.hw.percent=7;
    r.tick();
    assert(chunk(0)==err+"POWER\n" && !r.hw.staging);
    r.hw.hw.percent=70;
    r.tick();
    assert(full(hash())==err+"IMAGE\n"); // no target marker
    constexpr char model[]="SENT-R11-S3-N8-PLAYER-2";
    memcpy(bytes.data()+124,model,sizeof(model)-1); // split across two requests
    assert(full("1")==err+"IMAGE\n");
    r.hw.failCommit=true;
    assert(full(hash())==err+"IMAGE\n");
    assert(!r.hw.staging && !r.hw.committed);
    r.hw.failCommit=false;
    assert(full(hash())=="S2 41 OK REBOOT\n");
    assert(!r.hw.staging && r.hw.committed && r.hw.inactive==bytes);
    puts("PASS: player OTA host sink, declined, timeout, offline, write, commit, power, CRC, wrong target, read lock");
}
#endif

int main() {
#ifdef SENT_PLAYER
    updateTests();
#endif
    studioTests();
    motionTests();
    consumerIRTests();
    portalTests();
    labTests();
    foundation();
    gameTests();
    pairTest();
    challengeTests();
    platformTests();
    recordTests();
    pulseTests();
    soak();
    return 0;
}
