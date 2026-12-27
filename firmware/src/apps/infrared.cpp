#include "infrared.h"
namespace sent {
namespace {
const char* protocolNames[]={"RAW","NEC","Samsung","Sony","RC5","RC6","Invalid"};
const char* defaults[]={"Power","VolumeUp","VolumeDown","TempUp","TempDown","Mode","Input","Custom"};
bool near(int a,int b) { return abs(a-b)<=b/4+65; }
// Expand coalesced Manchester transitions. RC5 starts with a space that is not sampled.
bool manchester(Capture& c,bool rc6) {
    int half=rc6?444:889, n=0;
    bool cells[48]{};
    if (!rc6) ++n;
    for (int i=rc6?2:0;i<c.count;++i) {
        int q=(c.us[i]+half/2)/half;
        if (q<1 || q>(rc6?3:2) || n+q>48 || abs(c.us[i]-q*half)>half*4/10) return false;
        while (q--) cells[n++]=!(i&1);
    }
    int required=rc6?44:28;
    if (n==required-1) ++n;
    if (n!=required) return false;
    uint32_t data=0;
    for (int i=0,bit=0;i<n;++bit) {
        int width=(rc6 && bit==4)?2:1;
        if (cells[i]==cells[i+width] || (width==2 && (cells[i]!=cells[i+1] || cells[i+2]!=cells[i+3]))) return false;
        data=(data<<1)|(cells[i]==rc6);
        i+=2*width;
    }
    if (rc6) {
        if ((data>>17)!=8) return false;
        c.address=(data>>8)&255;
        c.command=data&255;
        c.bits=20;
        c.protocol=Capture::RC6;
    } else {
        if (!(data&8192)) return false;
        c.address=(data>>6)&31;
        c.command=(data&63)|((data&4096)?0:64);
        c.bits=14;
        c.protocol=Capture::RC5;
    }
    return true;
}
}
bool Capture::decode(const uint16_t* pulses,int n) {
    *this=Capture{};
    if (n<9 || n>limit || !(n&1)) return false;
    unsigned total=0, marks=0;
    for (int i=0;i<n;++i) {
        if (pulses[i]<120 || pulses[i]>11500) return false;
        total+=pulses[i];
        if (!(i&1)) marks+=pulses[i];
        us[i]=pulses[i];
    }
    if (total>350000 || total<6000 || marks>150000 || marks*10>total*8) return false;
    count=n;
    bool nec=near(us[0],9000), samsung=near(us[0],4500);
    if ((nec || samsung) && near(us[1],4500) && n<=67) {
        if (n!=67 || !near(us[66],560)) return false;
        uint32_t word=0;
        for (int i=0;i<32;++i) {
            if (!near(us[2+i*2],560)) return false;
            int space=us[3+i*2];
            if (near(space,1690)) word|=1u<<i;
            else if (!near(space,560)) return false;
        }
        command=(word>>16)&255;
        if ((command^(word>>24))!=255) return false;
        address=word&65535;
        if (nec && ((address&255)^(address>>8))==255) address&=255;
        protocol=nec?NEC:Samsung;
        bits=32;
    } else if (near(us[0],2400) && near(us[1],600) && n<=41) {
        if (n!=25 && n!=31 && n!=41) return false;
        uint32_t word=0;
        bits=(n-1)/2;
        for (int i=0;i<bits;++i) {
            if (!near(us[1+i*2],600)) return false;
            if (near(us[2+i*2],1200)) word|=1u<<i;
            else if (!near(us[2+i*2],600)) return false;
        }
        protocol=Sony;
        address=word>>7;
        command=word&127;
    } else if (near(us[0],2666) && near(us[1],889) && n<=45) {
        if (!manchester(*this,true)) return false;
    } else if (!manchester(*this,false)) protocol=Raw;
    return true;
}
bool Capture::similar(const Capture& b) const {
    if (count!=b.count || protocol!=b.protocol) return false;
    for (int i=0;i<count;++i) if (!near(us[i],b.us[i])) return false;
    return true;
}
void Infrared::capture(const uint16_t* pulses,int n,uint32_t ms) {
    if (frozen || kind==2 || !pulses) return;
    if (n==3 && size && recent[0].protocol==Capture::NEC && ms-last<250 &&
        near(pulses[0],9000) && near(pulses[1],2250) && near(pulses[2],560)) {
        recent[0].repeat=true;
        last=ms;
        return;
    }
    Capture frame;
    if (!frame.decode(pulses,n)) {
        if (kind==1) size=0;
        notice="Bad or partial frame";
        return;
    }
    bool same=size && recent[0].similar(frame);
    frame.repeat=same && ms-last<220;
    verified=frame.protocol!=Capture::Raw || same;
    last=ms;
    if (!frame.repeat) {
        for (int i=3;i>0;--i) recent[i]=recent[i-1];
        size=std::min(size+1,4);
    }
    recent[0]=frame;
    if (kind==1 && verified) frozen=true;
}
bool Infrared::load(Platform& io,Entry& entry) {
    return io.record(1+device*8+slot,&entry,sizeof(entry),false) && !entry.tag.name[12] &&
        entry.tag.name[0] && entry.wave.count<=Capture::limit && entry.wave.protocol<Capture::Invalid;
}
void Infrared::browse(Platform& io) {
    int old=slot;
    for (slot=0;slot<8;++slot) {
        Entry e;
        labels[slot]=load(io,e)?e.tag:Label{};
    }
    slot=old;
}
void Infrared::begin(Platform& io,int type) {
    kind=type;
    index=size=offset=slot=state=0;
    frozen=verified=sent=false;
    notice=nullptr;
    device=book.recent[0];
    if (kind!=0) browse(io);
}
void Infrared::send(Platform& io,int target) {
    slot=target;
    Entry e;
    Capture checked;
    if (!load(io,e) || !checked.decode(e.wave.us,e.wave.count)) { notice="Empty or invalid"; return; }
    int hz=checked.protocol==Capture::Sony?40000:
        (checked.protocol==Capture::RC5 || checked.protocol==Capture::RC6)?36000:38000;
    if (!io.emitIR(checked.us,checked.count,hz)) { notice="TX busy or offline"; return; }
    for (int i=0;i<6;++i) if (book.recent[i]==device) {
        for (int j=i;j>0;--j) book.recent[j]=book.recent[j-1];
        book.recent[0]=device;
        break;
    }
    sent=true;
    notice="IR sent";
}
bool Infrared::key(Platform& io,Key k) {
    int step=(k==Up || k==LongUp)?-1:1;
    if (k==Back) {
        if (!state) return false;
        state=0;
        return true;
    }
    if (kind==0) {
        if (k==Ok) frozen=!frozen;
        if (k==LongOk) line(io,"ir export");
        if (size && frozen && (k==Up || k==Down)) {
            index=wrap(index+step,size);
            offset=0;
        }
        if (size && frozen && (k==LongUp || k==LongDown))
            offset=wrap(offset/30+step,(recent[index].count+29)/30)*30;
        if (!frozen) index=offset=0;
        return true;
    }
    if (state) {
        if (k!=Ok) { state=0; return true; }
        Entry e;
        if (kind==1) {
            e.wave=recent[0];
            copyText(e.tag.name,defaults[slot]);
        }
        if (io.record(1+device*8+slot,&e,sizeof(e),true)) {
            labels[slot]=e.tag;
            notice=kind==1?"Saved":"Deleted";
            frozen=verified=false;
            size=0;
        } else notice="Storage error";
        state=0;
        return true;
    }
    if (k==Up || k==Down) {
        // The ninth item is always accessible, even with both holds mapped.
        slot=wrap(slot+step,kind==2?9:8);
    }
    if (slot==8) {
        if (k==Ok || k==LongUp || k==LongDown) {
            device=wrap(device+step,6);
            slot=0;
            browse(io);
        }
        return true;
    }
    if (k==LongUp || k==LongDown) {
        int bind=book.binds[device][k==LongDown];
        if (kind==2 && bind) send(io,bind-1);
        else {
            device=wrap(device+step,6);
            slot=0;
            browse(io);
        }
    }
    if (kind==1) {
        if (k==LongOk) { frozen=verified=false; size=0; }
        if (k==Ok) {
            if (size && verified) state=1;
            else notice="Capture first";
        }
    } else if (k==Ok) send(io,slot);
    else if (k==LongOk && labels[slot].name[0]) {
        Entry e;
        if (load(io,e)) {
            e.tag.favourite=!e.tag.favourite;
            if (io.record(1+device*8+slot,&e,sizeof(e),true)) labels[slot]=e.tag;
            else notice="Storage error";
        }
    }
    return true;
}
bool Infrared::line(Platform& io,const char* input) {
    if (strncmp(input,"ir ",3)) return false;
    const char* cmd=input+3;
    char text[100];
    if (!strcmp(cmd,"export") && size) {
        auto& w=recent[index];
        snprintf(text,sizeof(text),"IR %s A=%04X C=%04X bits=%u repeat=%d us=",protocolNames[w.protocol],w.address,w.command,w.bits,w.repeat);
        io.print(text);
        for (int i=0;i<w.count;++i) {
            snprintf(text,sizeof(text),"%u%s",w.us[i],i+1==w.count?"\n":",");
            io.print(text);
        }
        notice="Exported on USB";
        return true;
    }
    if (kind==0 || state || slot==8) return false;
    if (!strncmp(cmd,"device ",7) && isName(cmd+7,11)) copyText(book.devices[device],cmd+7);
    else if (!strncmp(cmd,"rename ",7) && isName(cmd+7,12)) {
        Entry e;
        if (!load(io,e)) { notice="Empty slot"; return true; }
        copyText(e.tag.name,cmd+7);
        if (!io.record(1+device*8+slot,&e,sizeof(e),true)) { notice="Storage error"; return true; }
        labels[slot]=e.tag;
    } else if (!strcmp(cmd,"delete") && kind==2) state=1;
    else if (!strcmp(cmd,"bind up")) book.binds[device][0]=slot+1;
    else if (!strcmp(cmd,"bind down")) book.binds[device][1]=slot+1;
    else if (!strcmp(cmd,"unbind")) book.binds[device][0]=book.binds[device][1]=0;
    else if (!strcmp(cmd,"next")) { device=(device+1)%6; browse(io); }
    else if (!strcmp(cmd,"recent")) {
        for (auto id:book.recent) { io.print(book.devices[id]); io.print("\n"); }
    } else return false;
    io.print("OK IR\n");
    return true;
}
void Infrared::draw(Screen& s) {
    char b[60];
    auto& w=recent[index];
    if (kind==0) {
        s.header("IR Analyser",frozen?"HOLD":"LIVE");
        if (!size) { s.center(25,"Point remote here"); s.footer("OK freeze"); return; }
        snprintf(b,sizeof(b),"%s %ub %s %d/%d",protocolNames[w.protocol],w.bits,w.repeat?"R":"",index+1,size);
        s.text(1,13,b);
        snprintf(b,sizeof(b),"A:%04X C:%04X +%d",w.address,w.command,offset);
        s.text(1,23,b);
        int x=0;
        for (int i=offset;i<w.count && i<offset+30 && x<126;++i) {
            int width=std::clamp(int(w.us[i]/450),1,4);
            int y=(i&1)?48:35;
            s.line(x,y,x+width,y);
            x+=width;
            s.line(x,35,x,48);
        }
        s.footer(frozen?"U/D hist Hold:window":"OK pause Hold:export");
        return;
    }
    s.header(kind==1?"Learn IR":"Universal IR",state?"CHECK":"");
    if (slot==8) {
        s.center(15,book.devices[device]);
        s.center(29,"Change device");
        s.footer("OK next  HOLD U prev");
        return;
    }
    snprintf(b,sizeof(b),"%s  %d/8 %s",book.devices[device],slot+1,labels[slot].favourite?"*":"");
    s.center(14,b);
    s.center(26,labels[slot].name[0]?labels[slot].name:defaults[slot]);
    if (state) {
        s.center(40,kind==1?(labels[slot].name[0]?"Overwrite command?":"Save to slot?"):"Delete command?");
        s.footer("OK yes  BACK no");
    } else if (kind==1) {
        s.center(40,!size?"Aim remote + press":!verified?"Raw: repeat to check":protocolNames[w.protocol]);
        s.footer("OK save  HOLD clear");
    } else {
        s.center(40,labels[slot].name[0]?"OK send / hold fav":"Empty - use Learn IR");
        s.footer((book.binds[device][0] || book.binds[device][1])?"U/D slot  Hold:bind":"U/D slot HOLD device");
    }
}
} // namespace sent
