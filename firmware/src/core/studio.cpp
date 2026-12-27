#include "badge.h"
#include <new>

namespace sent {
namespace {
constexpr char hex[]="0123456789abcdef";
#if defined(SENT_PLAYER) && !defined(SENT_DEVKIT)
constexpr char target[]="SENT-R11-S3-N8-PLAYER-2";
constexpr bool updatable=true;
#else
constexpr char target[]="SENT-OTHER";
constexpr bool updatable=false;
#endif
bool number(const char* s,uint32_t& result) {
    if (!s || !*s) return false;
    result=0;
    for (; *s; ++s) {
        if (*s<'0' || *s>'9' || result>(UINT32_MAX-uint32_t(*s-'0'))/10) return false;
        result=result*10+unsigned(*s-'0');
    }
    return true;
}
void encode(char* out,const void* ptr,size_t n) {
    auto p=static_cast<const uint8_t*>(ptr);
    while (n--) {
        *out++=hex[*p>>4];
        *out++=hex[*p++&15];
    }
    *out=0;
}
bool decode(uint8_t* dst,const char* src,size_t n) {
    for (size_t i=0;i<n;++i) {
        auto a=strchr(hex,*src++);
        auto b=strchr(hex,*src++);
        if (!a || !b) return false;
        dst[i]=uint8_t((a-hex)*16+(b-hex));
    }
    return true;
}
}
void Badge::readPicture() {
    auto p=std::unique_ptr<Picture>(new(std::nothrow) Picture);
    if (p && hw.record(pictureId,p.get(),sizeof(Picture),false) && p->valid()) art=std::move(p);
}
void Badge::studioReply(const char* state,const char* data) {
    char line[610];
    snprintf(line,sizeof(line),"S2 %lu %s%s%s\n",(unsigned long)usb.request,state,*data ? " " : "",data);
    hw.print(line);
}
void Badge::studioAsk(Approval reason) {
    usb.pending=reason;
    usb.asked=now;
    usb.until=now+30000;
    fresh=true;
    toastText[0]=0;
    if (reason!=Legacy) studioReply("WAIT");
    else hw.print("WAIT press OK\n");
}
void Badge::studioAbort() {
    if (usb.upgrading) hw.updateEnd(false);
    usb.upgrading=false;
    usb.art.reset();
    usb.staged=Profile{};
    usb.type=0;
    usb.pending=Idle;
    usb.offset=usb.total=usb.targetPos=0;
    usb.targetFound=false;
    usb.crc=~0u;
    fresh=true;
}
void Badge::studioClose() {
    if (!studioActive() && !usb.type) return;
    studioAbort();
    usb=Session{};
}
bool Badge::clearContacts(int at) {
    if (at>=db.used || !hw.hw.disk) return false;
    if (!save()) return false;
    int slot=at>=0 ? db.slots[at]-1 : -1;
    if (at<0) {
        db.used=0;
        std::fill_n(db.slots,maxCards,0);
    } else db.erase(at);
    mark();
    if (!save()) {
        if (hw.load(db)) dirty=false;
        return false;
    }
    mark();
    bool ok=save(); // supersede the old backup, too
    if (at<0) {
        for (int id=64;id<=127;++id) if (!hw.eraseRecord(id)) ok=false;
    } else if (slot>=0) {
        uint8_t group[8*180]{};
        if (hw.record(64+slot/8,group,sizeof(group),false)) {
            memset(group+(slot%8)*180,0,180);
            if (!hw.record(64+slot/8,group,sizeof(group),true)) ok=false;
        } else ok=false;
    }
    return ok;
}
bool Badge::playerReset() {
    if (!hw.hw.disk) return false;
    defaultProfile();
    db.profile.sync(db);
    db.packId=eventMode ? crc32(&flags,sizeof(flags)) : 0;
    mark();
    if (!save()) { if (hw.load(db)) dirty=false; return false; }
    mark();
    bool ok=save();
    art.reset();
    for (int i=0;i<=127;++i) if ((i<=pictureId || i>=64) && !hw.eraseRecord(i)) ok=false;
    lastAwards=0;
    reaction=0;
    return ok;
}
void Badge::studioKey(Key key) {
    if (key==Back || key==Home) {
        if (usb.pending==Legacy) hw.print("ERR declined\n");
        else if (usb.pending!=Idle) studioReply("ERR","DENIED");
        studioAbort();
        if (key==Home) studioClose();
        return;
    }
    if (usb.pending==Idle || now-usb.asked<180) return;
    const auto reason=usb.pending;
    if (key!=((reason==Restore || reason==Clear) ? Up : Ok)) return;
    usb.pending=Idle;
    usb.until=now+120000;
    bool ok=true;
    switch (reason) {
    case Open: usb.unlocked=true; break;
    case ReadBook: usb.book=true; break;
    case Remove: ok=clearContacts(int(usb.index)); break;
    case Clear: ok=clearContacts(-1); break;
    case Restore: ok=playerReset(); usb.book=false; break;
    case Legacy: setFromUsb(usb.legacy); memset(usb.legacy,0,sizeof(usb.legacy)); return;
    case Config: {
        db.profile.sync(db);
        const Profile old=db.profile;
        if (memcmp(&old,&usb.staged,sizeof(old))) {
            usb.staged.apply(db);
            mark();
            if (!save()) { old.apply(db); ok=false; }
        }
        homeAt=now;
        break;
    }
    case Art: {
        auto p=usb.art.get();
        ok=p && hw.record(pictureId,p,sizeof(Picture),true) && hw.record(pictureId,p,sizeof(Picture),false) &&
            p->valid() && p->size()==usb.total && crc32(p,p->size())==usb.check;
        if (ok) { art=std::move(usb.art); homeAt=now; }
        break;
    }
    case Flash:
        if (low || !hw.hw.disk) {
            studioAbort();
            return studioReply("ERR",low ? "POWER" : "STORAGE");
        }
        if (save() && hw.updateBegin(usb.total)) {
            usb.upgrading=true;
            usb.until=now+15000;
            studioReply("OK");
            return;
        }
        ok=false;
        break;
    default: return;
    }
    studioAbort();
    studioReply(ok ? "OK" : "ERR",ok ? "" : "STORAGE");
}
void Badge::studioCommand(const char* input) {
    char data[maxLine];
    copyText(data,input);
    char* args[6]{};
    unsigned n=0;
    for (char* p=data;p;) {
        if (n==6 || !*p || *p==' ') return;
        args[n++]=p;
        p=strchr(p,' ');
        if (p) *p++=0;
    }
    uint32_t id=0,a=0,b=0;
    if (n<2 || !number(args[0],id) || !id) return;
    auto is=[&](const char* verb,unsigned count=2) { return n==count && !strcmp(args[1],verb); };
    if (usb.pending!=Idle && !is("CLOSE") && !is("ABORT")) {
        auto prior=usb.request;
        usb.request=id;
        studioReply("ERR","BUSY");
        usb.request=prior;
        return;
    }
    usb.request=id;
    auto fail=[&](const char* why) { studioReply("ERR",why); };
    char out[520];
    if (is("HELLO")) {
        snprintf(out,sizeof(out),"SentCTF 2 %s %s 512 12 512",version,target);
        return studioReply("OK",out);
    }
    if (is("CLOSE")) { studioReply("OK"); return studioClose(); }
    if (is("ABORT")) { studioAbort(); return studioReply("OK"); }
    if (page!=Tagline || beaconMode) return fail("HOME");
    if (is("OPEN") && !usb.type) {
        usb.book=usb.unlocked=false;
        return studioAsk(Open);
    }
    if (!usb.unlocked || due(now,usb.until)) { fail("LOCKED"); return studioClose(); }
    usb.until=now+(usb.type ? 15000 : 120000);
    if (usb.type) {
        if (is("PART",4)) {
            const size_t len=strlen(args[3]);
            const size_t count=len/2;
            uint8_t bytes[128];
            if (!number(args[2],a) || a!=usb.offset || !count || count>128 || len%2 ||
                count>usb.total-a || !decode(bytes,args[3],count)) return fail("OFFSET");
            if (usb.type=='F') {
                if (low) { studioAbort(); return fail("POWER"); }
                // ESP32-S3 app image, including the app descriptor, never a ROM loader or merged flash file.
                if (!usb.upgrading || (!a && (count<36 || bytes[0]!=0xe9 || !bytes[1] || bytes[1]>16 ||
                    bytes[12]!=9 || bytes[13] || bytes[32]!=0x32 || bytes[33]!=0x54 || bytes[34]!=0xcd || bytes[35]!=0xab))) {
                    studioAbort(); return fail("IMAGE");
                }
                for (size_t i=0;i<count;++i) {
                    usb.crc^=bytes[i];
                    for (int j=0;j<8;++j) usb.crc=(usb.crc>>1)^(0xedb88320u & (0u-(usb.crc&1u)));
                    usb.targetPos=bytes[i]==target[usb.targetPos] ? usb.targetPos+1 : unsigned(bytes[i]==target[0]);
                    if (usb.targetPos==sizeof(target)-1) { usb.targetFound=true; usb.targetPos=0; }
                }
                if (!hw.updatePart(bytes,count)) { studioAbort(); return fail("WRITE"); }
            } else {
                auto p=usb.type=='A' ? reinterpret_cast<uint8_t*>(usb.art.get()) : reinterpret_cast<uint8_t*>(&usb.staged);
                memcpy(p+a,bytes,count);
            }
            usb.offset+=count;
            snprintf(out,sizeof(out),"%lu",(unsigned long)usb.offset);
            return studioReply("OK",out);
        }
        if (!is("END")) return fail("BUSY");
        if (usb.offset!=usb.total) return fail("SHORT");
        if (usb.type=='F') {
            if (low) { studioAbort(); return fail("POWER"); }
            const bool valid=usb.targetFound && ~usb.crc==usb.check;
            bool ok=valid && hw.updateEnd(true);
            if (ok) usb.upgrading=false;
            studioAbort();
            if (!ok) return fail("IMAGE");
            tell("Reset to boot update",5000);
            return studioReply("OK","REBOOT");
        }
        if (usb.type=='C') {
            if (crc32(&usb.staged,usb.total)==usb.check && usb.staged.valid()) return studioAsk(Config);
        } else if (usb.art && usb.art->valid() && usb.art->size()==usb.total && crc32(usb.art.get(),usb.total)==usb.check) {
            return studioAsk(Art);
        }
        studioAbort();
        return fail("INVALID");
    }
    if (is("STAT")) {
        snprintf(out,sizeof(out),"%d %d %d %u %lu %lu %u %u %u %u %u",hw.hw.percent,hw.hw.millivolts,
            int(hw.hw.disk),unsigned(hw.hw.oledAddress),(unsigned long)hw.hw.freeHeap,(unsigned long)hw.hw.minHeap,
            unsigned(db.used),unsigned(db.xp()),unsigned(db.solved),unsigned(db.me.role),unsigned(db.wins));
        return studioReply("OK",out);
    }
    if (is("RESET",3) && !strcmp(args[2],"PLAYER")) return studioAsk(Restore);
    if (is("BOOK")) {
        usb.book=false;
        return studioAsk(ReadBook);
    }
    if (is("CLEAR") && usb.book) return studioAsk(Clear);
    if (is("REMOVE",4) && usb.book && number(args[2],a) && number(args[3],b) && a<db.used && db.contacts[a].id==b) {
        usb.index=a;
        return studioAsk(Remove);
    }
    if (is("CARD",3) && usb.book && number(args[2],a) && a<db.used) {
        const Card& card=db.contacts[a];
        PublicFields more;
        if (db.slots[a] && !extra(hw,db,a,more,false)) return fail("STORAGE");
        char line[260];
        snprintf(line,sizeof(line),"%lu|%d|%d|%s|%s|%s",(unsigned long)card.id,card.team,card.role,card.name,card.link,more.text);
        encode(out,line,strlen(line));
        return studioReply("OK",out);
    }
    if ((is("SIZE",3) || is("READ",4)) && (!strcmp(args[2],"A") || !strcmp(args[2],"C"))) {
        db.profile.sync(db);
        bool image=*args[2]=='A';
        auto p=image ? reinterpret_cast<const uint8_t*>(art.get()) : reinterpret_cast<const uint8_t*>(&db.profile);
        size_t len=image ? (art ? art->size() : 0) : sizeof(Profile);
        if (n==3) snprintf(out,sizeof(out),"%u %lu",unsigned(len),(unsigned long)crc32(p,len));
        else {
            if (!number(args[3],a) || a>=len) return fail("OFFSET");
            encode(out,p+a,std::min<size_t>(128,len-a));
        }
        return studioReply("OK",out);
    }
    if (is("BEGIN",5) && number(args[3],a) && number(args[4],b)) {
        if (!strcmp(args[2],"C") && a==sizeof(Profile)) usb.type='C';
        else if (!strcmp(args[2],"A") && a>=1052 && a<=sizeof(Picture) && (a-28)%1024==0) {
            usb.art.reset(new(std::nothrow) Picture);
            if (!usb.art) return fail("RAM");
            usb.type='A';
        } else if (!strcmp(args[2],"F") && updatable && a>=65536 && a<=3342336) {
            if (low) return fail("POWER");
            if (!hw.hw.disk) return fail("STORAGE");
            usb.type='F';
        }
        else return fail("SIZE");
        usb.total=a;
        usb.check=b;
        usb.offset=0;
        usb.until=now+15000;
        if (usb.type=='F') return studioAsk(Flash);
        return studioReply("OK");
    }
    fail("REQUEST");
}
void Badge::studioDraw() {
    static const char* actions[]={"Receiving data","Read my profile?","Save new profile?","Replace artwork?",
        "Read all contacts?","Remove contact?","Clear all contacts?","Erase player data?","Install firmware?","Change setting?"};
    display.header("Badge Studio","USB");
    display.center(17,actions[usb.pending]);
    if (usb.pending==Idle) {
        display.progress(10,34,108,usb.offset,usb.total);
        display.footer("BACK cancel");
    } else {
        const bool erase=usb.pending==Clear || usb.pending==Restore;
        const char* context=usb.pending==Config ? usb.staged.handle : usb.pending==Remove ? db.contacts[usb.index].name :
            usb.pending==Flash ? "Trusted image only" : erase ? "Cannot undo" : "Trusted laptop only";
        display.center(34,context);
        display.footer(erase ? "UP erase / BACK no" : "OK allow / BACK no");
    }
}
}  // namespace sent
