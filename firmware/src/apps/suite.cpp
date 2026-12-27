#include "suite.h"
namespace sent {
namespace {
constexpr const char* names[] = {"Sentinel Radar","Wi-Fi Tripwire","BLE Spam Detector","Wireless Dashboard",
    "USB HID Lesson","IoT Playground","IR Analyser","Doomscroll","Universal IR","Learn IR","Camera Shutter",
    "Media Controller","USB Macro Pad","Lion Portal"};
constexpr Tool securityTools[] = {Radar,Trip,Spam,Dash,Demo,Playground,Analyse,Portal};
constexpr Tool remoteTools[] = {Scroll,Universal,Learn,Camera,Media,Macro};
constexpr const char* scrollNames[] = {"Android / arrows","iOS / wheel","Page keys"};
constexpr const char* profiles[] = {"Productivity","VS Code","Discord","OBS Studio","Browser","Media"};
constexpr const char* os[] = {"Windows","Linux","macOS"};
constexpr int seconds[] = {3,5,8,10,15,30,60};
constexpr int delays[] = {0,3,5,10};
constexpr char message[] = "unknown usb devices can type as you trust only your own hardware";
struct Action { const char* name; Stroke key; };
constexpr Action actions[] = {
    {"Up",{1,0,82}},{"Down",{1,0,81}},{"Vol+",{3,0,233}},{"Vol-",{3,0,234}},
    {"Play",{3,0,205}},{"Like L",{1,0,15}},{"Wheel+",{2,0,5}},{"Wheel-",{2,0,251}},
    {"PgUp",{1,0,75}},{"PgDn",{1,0,78}},
    {"Copy",{1,1,6}},{"Paste",{1,1,25}},{"Save",{1,1,22}},{"Undo",{1,1,29}},
    {"Redo",{1,3,29}},{"All",{1,1,4}},{"Find",{1,1,9}},{"Files",{1,1,19}},
    {"Format",{1,6,9}},{"Search",{1,3,9}},{"CmdPal",{1,3,19}},{"Toggle",{1,1,56}},
    {"Mic",{1,3,16}},{"Deafen",{1,3,7}},{"Mute",{3,0,226}},
    {"F13",{1,0,104}},{"F14",{1,0,105}},{"F15",{1,0,106}},
    {"F16",{1,0,107}},{"F17",{1,0,108}},{"F18",{1,0,109}},
    {"PrevTab",{1,3,43}},{"NextTab",{1,1,43}},{"NewTab",{1,1,23}},
    {"Back",{1,4,80}},{"Forward",{1,4,79}},{"Reload",{1,1,21}},
    {"Prev",{3,0,182}},{"Next",{3,0,181}},{"Space",{1,0,44}}
};
bool valid(const PreferencesLab& c) {
    if (c.profile>=3 || c.interval>=7 || c.camera>=4 || c.platform>=3 || c.macro>=6 ||
        !c.sensitivity || c.sensitivity>9 || c.warning>=5) return false;
    for (auto& p:c.shortcuts) for (auto k:p) if (k>=countOf(actions) || k==6 || k==7) return false;
    for (auto& p:c.scroll) for (auto k:p) if (k>9 && k!=39) return false;
    return true;
}
}
void Suite::notify(const char* text) {
    copyText(note,text);
    noticeUntil = now+1350;
}
bool Suite::start(Radio next) {
    if (mode == next) return true;
    if (mode==Radio::Portal) {
        memset(io.hw.apKey,0,sizeof(io.hw.apKey));
        memset(io.hw.apName,0,sizeof(io.hw.apName));
        io.airLab.linked=false;
    }
    if (next!=Radio::Off) io.airLab=Telemetry{};
    if (!io.setRadio(next,0,0)) {
        mode = Radio::Off;
        notify("Radio failed - retry");
        return false;
    }
    mode = next;
    return true;
}
void Suite::open(bool remote,const Data& d,uint32_t ms) {
    remoteMenu = remote;
    allowBle = d.ble;
    allowIR = d.ir;
    now = ms;
    pos = 0;
    app = Shelf;
    note[0] = 0;
    if (!io.record(0,&cfg,sizeof(cfg),false) || !valid(cfg)) cfg = PreferencesLab{};
    bool ok=io.record(49,&ir.book,sizeof(ir.book),false);
    for (int i=0;i<6;++i) {
        if (ir.book.devices[i][11] || ir.book.recent[i]>=6 || ir.book.binds[i][0]>8 || ir.book.binds[i][1]>8) ok=false;
    }
    if (!ok) ir.book=Infrared::Directory{};
    bookHash=crc32(&ir.book,sizeof(ir.book));
    savedHash = crc32(&cfg,sizeof(cfg));
}
void Suite::save() {
    auto current=crc32(&ir.book,sizeof(ir.book));
    if (bookHash!=current) {
        if (io.record(49,&ir.book,sizeof(ir.book),true)) bookHash=current;
        else notify("IR book not saved");
    }
    uint32_t hash = crc32(&cfg,sizeof(cfg));
    if (hash == savedHash) return;
    if (io.record(0,&cfg,sizeof(cfg),true)) savedHash = hash;
    else notify("Settings not saved");
}
void Suite::close() {
    start(Radio::Off);
    save();
    memset(pin,0,sizeof(pin));
    io.airLab=Telemetry{};
    imported = running = automatic = clicked = false;
    app = Shelf;
}
void Suite::enter(Tool t) {
    if (!allowBle && (t==Scroll || t==Media || t==Camera || t==Spam || t==Dash)) {
        notify("Enable BLE first");
        return;
    }
    if (!allowIR && (t==Universal || t==Analyse || t==Learn)) {
        notify("Enable IR first");
        return;
    }
    app = t;
    if (listening() || app==Universal) {
        ir.begin(io,app==Analyse?0:app==Learn?1:2);
        if (listening() && !io.hw.irRx) notify("IR receiver offline");
        if (app==Universal && !io.hw.irTx) notify("IR emitter offline");
    }
    phase = letter = 0;
    view=cursor=alarmCount=anomaly=baseline=0;
    bucket=0;
    motion=Motion{};
    memset(trend,0,sizeof(trend));
    copyText(pin,"00000000");
    if (app==Dash || app==Spam) start(app==Dash?Radio::Survey:Radio::Monitor);
    changed = flashUntil = now;
    if (app==Scroll || app==Media || app==Camera) start(Radio::Remote);
}
void Suite::interrupt() {
    if (app==Demo || app==Camera || app==Scroll) {
        automatic = clicked = false;
        if (app != Scroll && running) {
            running = false;
            phase = -1;
            notify("Cancelled");
        }
    }
}
bool Suite::key(Key k,uint32_t ms) {
    now = ms;
    note[0] = 0;
    if (app==Shelf) {
        if (k==Back) return false;
        if (k==Up || k==Down) pos=wrap(pos+(k==Up?-1:1),remoteMenu?countOf(remoteTools):countOf(securityTools));
        if (k==Ok) enter(remoteMenu?remoteTools[pos]:securityTools[pos]);
        return true;
    }
    if (listening() || app==Universal) {
        if (!ir.key(io,k)) close();
        return true;
    }
    if (imported) {
        if (k==Ok) {
            cfg = staged;
            notify("Mapping applied");
            save();
        }
        imported = false;
        return true;
    }
    if (k==Back) {
        if ((app==Demo || app==Camera) && (running || phase==-1)) {
            interrupt();
            phase = 0;
            return true;
        }
        if (app==Macro && running) running=false;
        else close();
        return true;
    }
    if (app==Portal) {
        if (k==Ok && mode==Radio::Off && start(Radio::Portal)) deadline=now+60000;
        return true;
    }
    if (app<=Dash || app==Playground) keyAir(k);
    else handleRemote(k);
    return true;
}
bool Suite::action(int i) {
    if (i<0 || i>=countOf(actions)) return false;
    auto key = actions[i].key;
    const bool ble = app!=Macro;
    if (!ble && cfg.platform==2 && key.report==1 && (key.modifiers&1) && key.code!=43)
        key.modifiers = (key.modifiers&~1)|8;
    if (!io.press(ble,key)) {
        notify("HID not ready");
        automatic = false;
        return false;
    }
    flashUntil = now+155;
    return true;
}
void Suite::handleRemote(Key k) {
    const int slot = k==Up?0:k==Down?1:k==Ok?2:k==LongUp?3:k==LongDown?4:5;
    if (app==Demo) {
        if (k==Ok && !running && phase>=0) {
            if (!io.remote.usbReady) { notify("USB HID unavailable"); return; }
            if (!phase) { phase=1; deadline=now+15000; return; }
            letter=0;
            running=true;
            deadline=now+5000;
        }
    } else if (app==Macro) {
        if (running) action(cfg.shortcuts[cfg.macro][slot]);
        else if (k==Up || k==Down) cfg.macro=wrap(cfg.macro+(k==Up?-1:1),6);
        else if (k==LongOk) cfg.platform=(cfg.platform+1)%3;
        else if (k==Ok) running=true;
    } else if (mode!=Radio::Remote) {
        if (k==Ok && (app==Scroll || app==Camera || app==Media)) start(Radio::Remote);
    } else if (app==Scroll && !running && io.remote.connected) {
        if (k==Up || k==Down) cfg.profile=wrap(cfg.profile+(k==Up?-1:1),3);
        if (k==LongOk) cfg.interval=(cfg.interval+1)%7;
        if (k==Ok) running=true;
    } else if (!io.remote.connected) notify("Pair SentCTF Pad");
    else if (app==Scroll) {
        auto& map=cfg.scroll[cfg.profile];
        if (k==LongOk) {
            clicked=false;
            automatic=!automatic;
            nextAction=now+1000*seconds[cfg.interval];
        } else if (k==Ok) {
            if (clicked && !due(now,tapDue)) {
                clicked=false;
                action(map[5]);
            } else {
                clicked=true;
                tapDue=now+340;
            }
        } else action(map[slot]);
    } else if (app==Media) {
        const int media[] = {37,38,4,2,3,24};
        action(media[slot]);
    } else if (app==Camera && !running) {
        if (k==Up || k==Down) cfg.camera=wrap(cfg.camera+(k==Up?-1:1),4);
        if (k==LongUp || k==LongDown) cfg.interval=wrap(cfg.interval+(k==LongUp?-1:1),7);
        if (k==Ok || k==LongOk) {
            phase=0;
            running=true;
            automatic=k==LongOk;
            deadline=now+1000*(automatic?seconds[cfg.interval]:delays[cfg.camera]);
        }
    }
}
void Suite::tickRemote() {
    if (app==Demo && phase==1 && !running && (!io.remote.usbReady || due(now,deadline))) {
        phase=0;
        notify("Confirmation expired");
    }
    if (app==Demo && running) {
        if (!io.remote.usbReady) {
            running=false;
            phase=0;
            notify("USB disconnected");
        } else if (due(now,deadline)) {
            const char c=message[letter];
            // Only the printable, compiled-in notice. No newline or input buffer.
            if (!io.press(false,{1,0,uint16_t(c==' '?44:4+c-'a')})) {
                notify("USB busy - stopped");
                running=false;
                phase=0;
            } else if (!message[++letter]) {
                running=false;
                phase=0;
                notify("Notice complete");
            } else deadline=now+85;
        }
    }
    if (mode!=Radio::Remote) return;
    if (!io.remote.connected) {
        automatic=clicked=false;
        if (app==Camera) running=false;
        return;
    }
    if (app==Scroll && running) {
        if (clicked && due(now,tapDue)) {
            action(cfg.scroll[cfg.profile][2]);
            clicked=false;
        }
        if (automatic && due(now,nextAction)) {
            action(cfg.scroll[cfg.profile][1]);
            nextAction=now+1000*seconds[cfg.interval];
        }
    }
    if (app==Camera && running && due(now,deadline)) {
        if (action(2)) notify("Volume + sent");
        running=automatic;
        deadline=now+1000*seconds[cfg.interval];
    }
}
void Suite::tick(uint32_t ms) {
    now=ms;
    if (ir.notice) { notify(ir.notice); ir.notice=nullptr; }
    if (ir.sent) { flashUntil=now+250; ir.sent=false; }
    if (app==Portal) {
        if (mode==Radio::Portal && due(now,deadline)) {
            start(Radio::Off);
            notify("Portal closed");
        }
        return;
    }
    if (app<=Dash || app==Playground) tickAir();
    else tickRemote();
}
uint32_t Suite::light() const {
    if (app==Shelf) return 0;
    if (app==Playground && mode==Radio::Appliance) {
        constexpr uint32_t lamps[]={0,0xff0000,0x00ff00,0x0000ff,0xffffff};
        return lamps[io.airLab.colour%5];
    }
    if (app==Spam && mode==Radio::Monitor) return anomaly==1?0xff1200:anomaly?0xffb300:0x00331a;
    if ((app==Radar || app==Trip) && mode!=Radio::Off) {
        if (mode==Radio::WireTx || !motion.ready || !motion.live(now)) return 0x1149ff;
        return motion.alarm?0xff0000:motion.intensity>=18?0xffbf00:0x00ff25;
    }
    if (app==Demo && running) return 0xff3100;
    if (app==Camera && running) return (deadline-now)<1000?0xff2500:0xffad00;
    if (!due(now,flashUntil)) return 0x42ff9a;
    return automatic?0x0950bb:0;
}
void Suite::drawTitle(Screen& s,const char* status) {
    s.header(names[app],status);
}
void Suite::drawRemote(Screen& s) {
    char b[48];
    const auto& link=io.remote;
    if (app==Demo) {
        drawTitle(s,running?"ACTIVE":link.usbReady?"USB":"OFF");
        if (!running) {
            s.center(15,phase?"Confirm authorised":"Own computer only");
            s.center(28,phase?"editor is focused":"Open blank editor");
            s.center(41,"Fixed text only");
            s.footer(phase?"OK start  BACK exit":"OK review  BACK exit");
        } else {
            if (!letter) snprintf(b,sizeof(b),"%u",unsigned((std::max(0,int(deadline-now))+999)/1000));
            else copyText(b,"TYPING");
            s.center(20,b,2);
            s.progress(4,43,120,letter,sizeof(message)-1);
            s.footer("BACK STOP NOW");
        }
        return;
    }
    if (app==Macro && !running) {
        drawTitle(s,link.usbReady?"USB":"OFF");
        s.center(16,profiles[cfg.macro]);
        s.center(29,os[cfg.platform]);
        s.center(42,"Hold OK: layout");
        s.footer("UP/DN profile  OK go");
        return;
    }
    if (app!=Macro && !link.connected) {
        drawTitle(s,"PAIR");
        s.center(15,"SentCTF Pad");
        if (link.pin>=0) {
            snprintf(b,sizeof(b),"%06d",link.pin);
            s.center(29,b,2);
        } else s.center(32,mode==Radio::Off?"OK retry":"Waiting for host");
        s.footer("Bluetooth  BACK exit");
        return;
    }
    drawTitle(s,app==Macro?(link.usbReady?"USB":"OFF"):"ON");
    if (app==Scroll && !running) {
        s.center(15,scrollNames[cfg.profile]);
        snprintf(b,sizeof(b),"Hold OK: auto %ds",seconds[cfg.interval]);
        s.center(28,b);
        s.center(41,"UP/DN change mode");
        s.footer("OK run  BACK exit");
    } else if (app==Macro || app==Scroll) {
        auto* map=app==Macro?cfg.shortcuts[cfg.macro]:cfg.scroll[cfg.profile];
        const char* buttons[] = {"UP","DN","OK"};
        for (int i=0;i<3;++i) {
            s.text(1,15+i*12,buttons[i]);
            s.text(22,15+i*12,actions[map[i]].name);
            s.text(72,15+i*12,actions[map[i+3]].name);
        }
        s.footer(app==Macro?"Tap / hold  BACK set":automatic?"AUTO ON  hold OK off":"2xOK like Hold:auto");
    } else if (app==Camera) {
        if (running) {
            int left=std::max(0,int(deadline-now));
            snprintf(b,sizeof(b),"%d",(left+999)/1000);
            s.center(18,b,2);
            s.progress(4,42,120,left,1000*(automatic?seconds[cfg.interval]:delays[cfg.camera]));
            s.footer("BACK cancel");
        } else {
            snprintf(b,sizeof(b),"UP/DN timer %ds",delays[cfg.camera]);
            s.center(16,b);
            snprintf(b,sizeof(b),"Hold U/D loop %ds",seconds[cfg.interval]);
            s.center(29,b);
            s.center(42,"Open camera first");
            s.footer("OK snap HOLD OK loop");
        }
    } else {
        s.center(15,"UP prev   DOWN next");
        s.center(27,"Hold U/D volume +/-");
        for (int i=0;i<13;++i) {
            int h=2+((i*7+int(now/110))%10);
            s.box(14+i*8,51-h,4,h);
        }
        s.footer("OK play  HOLD mute");
    }
}
void Suite::draw(Screen& s) {
    if (app==Shelf) {
        int n=remoteMenu?countOf(remoteTools):countOf(securityTools), first=std::clamp(pos-1,0,n-4);
        s.header(remoteMenu?"REMOTE CONTROL":"SECURITY LAB","SCTF");
        // White header: OLED-safe negative space icons, directional pad and shield.
        if (remoteMenu) {
            s.box(90,4,9,3,false);
            s.box(93,1,3,9,false);
        } else {
            s.box(90,2,8,5,false);
            s.box(91,7,6,1,false);
            s.box(93,8,2,1,false);
            s.dot(94,4);
        }
        for (int i=0;i<4;++i) s.row(i,names[remoteMenu?remoteTools[first+i]:securityTools[first+i]],i+first==pos);
        s.footer("OK open  BACK return");
    } else if (app==Portal) {
        if (mode==Radio::Portal) {
            char line[24];
            snprintf(line,sizeof(line),"%us",unsigned((deadline-now+999)/1000));
            drawTitle(s,line);
            s.center(13,io.hw.apName);
            snprintf(line,sizeof(line),"Key: %s",io.hw.apKey);
            s.center(24,line);
            s.center(35,"http://192.168.4.1");
            s.center(45,io.airLab.linked?"Phone connected":"Join badge Wi-Fi");
            s.footer("BACK stop hotspot");
        } else {
            drawTitle(s,"OFF");
            s.center(14,"Private Wi-Fi  60s");
            s.center(26,"One guest / offline");
            s.center(38,"Joke page, not BLE");
            s.footer("OK start  BACK exit");
        }
    } else if (imported) {
        s.header("USB / MAPPING");
        s.center(20,"Apply new bindings?");
        s.center(36,"No keys sent");
        s.footer("OK save  BACK cancel");
    } else if (listening() || app==Universal) ir.draw(s);
    else if (app<=Dash || app==Playground) drawAir(s);
    else drawRemote(s);
    // Brief entry wipe. No delay in the input or radio loops.
    if (app!=Shelf && now-changed<125) {
        int edge=int((now-changed)*128/125);
        s.box(edge,11,128-edge,53,false);
        s.line(edge,11,edge,63);
    }
    if (note[0] && !due(now,noticeUntil)) {
        s.box(0,53,128,11);
        s.center(55,note,1,false);
    }
}
bool Suite::configLine(const char* input) {
    if ((app!=Scroll && app!=Macro) || running || imported) return false;
    bool pad=app==Macro;
    int n=pad?6:3;
    if (!strcmp(input,"map export")) {
        char row[80];
        for (int p=0;p<n;++p) {
            auto* a=pad?cfg.shortcuts[p]:cfg.scroll[p];
            snprintf(row,sizeof(row),"map %d %u %u %u %u %u %u\n",p,a[0],a[1],a[2],a[3],a[4],a[5]);
            io.print(row);
        }
        return true;
    }
    if (strncmp(input,"map ",4)) return false;
    unsigned p,a[6];
    char junk;
    if (sscanf(input,"map %2u %2u %2u %2u %2u %2u %2u%c",&p,&a[0],&a[1],&a[2],&a[3],&a[4],&a[5],&junk)==7 && p<unsigned(n)) {
        staged=cfg;
        auto* row=pad?staged.shortcuts[p]:staged.scroll[p];
        for (int i=0;i<6;++i) row[i]=a[i]<40?a[i]:255;
        if (valid(staged)) {
            imported=true;
            io.print("Confirm on badge\n");
            return true;
        }
    }
    io.print("ERR mapping\n");
    return true;
}
bool Suite::command(const char* input) {
    if (listening() || app==Universal) {
        bool handled=ir.line(io,input);
        if (handled) save();
        return handled;
    }
    if (app==Radar || app==Playground || app==Trip) return lineAir(input);
    return configLine(input);
}
} // namespace sent
