#include "types.h"

namespace sent {
namespace {
bool clean(const char* s, size_t n) {
    const auto* end=static_cast<const char*>(memchr(s,0,n));
    if (!end) return false;
    for (auto p=s; p<end; ++p) if (*p<32 || *p>126 || *p=='|') return false;
    for (auto p=end; p<s+n; ++p) if (*p) return false;
    return true;
}
bool webLink(const char* s) {
    if (!*s) return true;
    if (strncmp(s,"https://",8)) return false;
    const size_t host=strcspn(s+8,"/?#");
    if (!host || s[8]=='.' || s[7+host]=='.') return false;
    for (auto p=s+8;p<s+8+host;++p) {
        if (!strchr("-0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.",*p)) return false;
    }
    return !strpbrk(s," <>\"'\\`|");
}
struct Entry { uint32_t owner; PublicFields fields; };
}
void PublicFields::field(unsigned i,char* dst,size_t n) const {
    dst[0]=0;
    auto p=text;
    while (i--) {
        p=strchr(p,'|');
        if (!p) return;
        ++p;
    }
    const auto len=strcspn(p,"|");
    if (len<n) { memcpy(dst,p,len); dst[len]=0; }
}
bool PublicFields::valid() const {
    if (text[175]) return false;
    int i=0;
    const char* p=text;
    const int limits[]={20,16,40,72,72,72,72,72};
    for (const char* q=p;;++q) {
        if (*q && (*q<32 || *q>126)) return false;
        if (*q && *q!='|') continue;
        if (i>=8 || q-p>limits[i]) return false;
        if (i>=3) {
            char link[73];
            field(i,link,sizeof(link));
            if (!webLink(link)) return false;
        }
        if (!*q) {
            for (auto r=q; r<text+sizeof(text);++r) if (*r) return false;
            return i==7 || !*text;
        }
        p=q+1;
        ++i;
    }
}
bool Profile::publish(PublicFields& out) const {
    out=PublicFields{};
    const char* parts[]={name,teamName,status,url[0],url[1],url[2],url[3],url[4]};
    size_t used=0;
    for (unsigned i=0;i<8;++i) {
        if (i) {
            if (used>=sizeof(out.text)-1) return false;
            out.text[used++]='|';
        }
        const char* p=(share&(1<<i)) ? parts[i] : "";
        if (used+strlen(p)>=sizeof(out.text)) return false;
        memcpy(out.text+used,p,strlen(p));
        used+=strlen(p);
    }
    return true;
}
bool Profile::valid() const {
    if (schema!=1 || team>3 || led>5 || contrast>5 || timeout>4 || effects>2 || ir>1 || ble>1 || clock>1 ||
        layout>5 || power>2 || idle>5 || mood>7 || costume>11 || cadence>3 || react>1 || showName>1 ||
        !screens || screens>31 || interval<3 || interval>120 || primary>5 || panel>2 || saver>2) return false;
    for (auto b:reserved) if (b) return false;
    for (auto b:pad) if (b) return false;
    if (!clean(handle,sizeof(handle)) || !isName(handle) || !clean(name,sizeof(name)) ||
        !clean(teamName,sizeof(teamName)) || !clean(status,sizeof(status))) return false;
    for (auto& u:url) if (!clean(u,sizeof(u)) || !webLink(u)) return false;
    PublicFields fields;
    return (!primary || ((share & (4<<primary)) && *url[primary-1])) && publish(fields);
}
void Profile::sync(const Data& d) {
    copyText(handle,d.me.name);
    team=d.me.team;
    led=d.led;
    contrast=d.contrast;
    timeout=d.timeout;
    effects=d.effects;
    ir=d.ir;
    ble=d.ble;
    clock=d.allowTime;
}
const char* Profile::qr(int slot) const {
    if (!slot) return handle;
    return slot<=5 && slot>0 && (share & (4<<slot)) && *url[slot-1] ? url[slot-1] : nullptr;
}
void Profile::apply(Data& d) const {
    d.profile=*this;
    copyText(d.me.name,handle);
    d.me.team=team;
    d.led=led;
    d.contrast=contrast;
    d.timeout=timeout;
    d.effects=effects;
    d.ir=ir;
    d.ble=ble;
    d.allowTime=clock;
    const char* link=primary ? qr(primary) : "";
    copyText(d.me.link,link && isLink(link) ? link : "");
}
bool Picture::valid() const {
    if (version!=1 || !count || count>frameCount || reserved || loop>1) return false;
    for (unsigned i=0;i<frameCount;++i) {
        if (i<count ? delay[i]<100 || delay[i]>10000 : delay[i]!=0) return false;
    }
    return true;
}
unsigned Picture::frame(uint32_t ms) const {
    uint32_t total=0;
    for (unsigned i=0;i<count;++i) total+=delay[i];
    if (!total) return 0;
    if (loop) ms%=total;
    for (unsigned i=0;i<count;++i) {
        if (ms<delay[i]) return i;
        ms-=delay[i];
    }
    return count-1;
}
bool extra(Platform& hw,const Data& db,int index,PublicFields& fields,bool write) {
    if (index<0 || index>=db.used) return false;
    const int slot=db.slots[index]-1;
    if (slot<0 || slot>=maxCards) return false;
    Entry group[8]{};
    int file=64+slot/8;
    bool found=hw.record(file,group,sizeof(group),false);
    auto& e=group[slot%8];
    if (write) {
        if (!found) {
            for (int j=0;j<db.used;++j) {
                if (j!=index && db.slots[j] && (db.slots[j]-1)/8==slot/8) return false;
            }
        }
        e.owner=db.contacts[index].id;
        e.fields=fields;
        return hw.record(file,group,sizeof(group),true);
    }
    if (!found || e.owner!=db.contacts[index].id || !e.fields.valid()) return false;
    fields=e.fields;
    return true;
}
}  // namespace sent
