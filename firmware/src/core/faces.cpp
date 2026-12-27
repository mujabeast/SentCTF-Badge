#include "badge.h"

namespace sent {
namespace {
constexpr const char* channels[]={"Handle","GitHub","LinkedIn","Telegram","Website","Other"};
constexpr unsigned waits[]={0,15,30,60,120,300};
constexpr unsigned tempos[]={0,360,225,135};
constexpr const char* moods[]={"Friendly","Sleepy","Chaotic","Curious","Racer","Shy","Playful","Serious"};
// Pixel primitives. Only the body lifts on a breath; the feet and shadow stay planted.
void oval(Screen& s,int x,int y,int a,int b,bool ink=true) {
    for (int v=-b;v<=b;++v) {
        int u=a;
        while (u>0 && u*u*b*b+v*v*a*a>a*a*b*b) --u;
        s.box(x-u,y+v,2*u+1,1,ink);
    }
}
void star(Screen& s,int x,int y,int arm) {
    s.box(x-arm,y,arm*2+1,1);
    s.box(x,y-arm,1,arm*2+1);
    if (arm>2) s.box(x-1,y-1,3,3);
}
void lion(Screen& s,int x,int y,int style,int step,int action,bool asleep) {
    const int bounce[]={0,1,3,5,6,5,3,1};
    int f=step&7;
    const bool party=action==1 || action==3 || action==5 || style==11;
    bool sad=action==4;
    bool sleepy=asleep || style==1;
    bool flag=style==5 || action==6;
    bool laptop=style==6;
    bool hood=style==8;
    bool wave=action==2 || action==1 || (style==0 && step%48<6);
    int jump=party ? bounce[f] : 0;
    int bottom=y+21-jump;
    int cy=y-jump+(sleepy ? 3 : (f<3));
    const int look=step%36;
    int side=look<6 ? 1 : (look>26 ? -1 : 0);
    // Feet, body, curling tail, ears, swept crest and double mane.
    if (jump) s.box(x-8,y+23,17,1);
    s.line(x-13,bottom-6,x-21,bottom-8);
    s.line(x-21,bottom-8,x-24,bottom-10-f/3);
    oval(s,x-24,bottom-11-f/3,2,3);
    oval(s,x,bottom-6,15,7);
    for (int d:{-1,1}) {
        oval(s,x+d*10,bottom,4,3);
        s.box(x+d*10-1,bottom,1,2,false);
        s.dot(x+d*10+1,bottom,false);
    }
    oval(s,x,cy,21,17);
    oval(s,x,cy,20,16,false);
    if (hood) {
        oval(s,x,cy-3,20,17);
        oval(s,x,cy,17,14,false);
    }
    for (int d:{-1,1}) {
        int ear=cy-10-(step%23==4 && d>0 ? 2 : 0);
        oval(s,x+d*12,ear,4,4);
        oval(s,x+d*12,ear,2,2,false);
    }
    for (int i=0;i<6;++i) {
        s.box(x-8+i/2,cy-17+i,2,1);
        s.box(x-5+i/2,cy-17+i,2,1);
    }
    x+=side;
    oval(s,x,cy-1,13,10);
    oval(s,x,cy+3,14,6);
    bool blink=step%21==14 || sleepy || sad;
    for (int d:{-1,1}) {
        int eye=x+5*d;
        if (blink || party || style==2) {
            s.box(eye-2,cy-2,5,1,false);
            int shift=sleepy ? -1 : 1;
            s.dot(eye-2,cy-2+shift,false);
            s.dot(eye+2,cy-2+shift,false);
        } else {
            s.box(eye-1+side,cy-4,3,4,false);
            s.dot(eye-1+side,cy-4);
        }
        if (style==10 || sad) for (int i=0;i<4;++i) s.dot(eye+d*i,cy-6+(sad?1:-1)*i/2,false);
        s.dot(x+8*d,cy+1,false);
        s.dot(x+10*d,cy+1,false);
        s.dot(x+9*d,cy+3,false);
        s.dot(x+d,cy+3,false);
        s.dot(x+2*d,cy+4,false);
        s.dot(x+3*d,cy+3,false);
    }
    s.box(x,cy+1,1,2,false);
    if (sleepy && f<3) oval(s,x,cy+4,2,2,false);
    if (style==4 || action==8) {
        s.box(x-12,cy-5,25,2,false);
        for (int d:{-1,1}) {
            oval(s,x+6*d,cy-3,5,4,false);
            s.line(x+6*d-2,cy-3,x+6*d,cy-5);
        }
    }
    x-=side;
    if (style==3) {
        s.box(x-10,cy-18,21,2);
        for (int d:{-1,1}) {
            s.line(x+d*10,cy-18,x+d*20,cy-8);
            s.box(x+d*20-3,cy-6,7,13);
            s.box(x+d*20-1,cy-5,3,10,false);
            s.box(x+d*20,cy-3+f/3,1,4);
        }
    }
    if (style==7 || action==9) {
        s.box(x-8,cy-18,17,7);
        s.box(x-8,cy-23,2,6);
        s.box(x+7,cy-23,2,6);
        s.box(x-1,cy-24,3,7);
        for (int i=0;i<4;++i) {
            s.box(x-8,cy-21+i,i+1,1);
            s.box(x+8-i,cy-21+i,i+1,1);
            s.box(x-i,cy-21+i,2*i+1,1);
        }
        s.box(x-6,cy-14,13,1,false);
        star(s,x+13,cy-20,1+(f%3));
    }
    if (hood) for (int d:{-1,1}) s.box(x+d*4,bottom-5,1,5,false);
    if (flag) {
        int px=x+21;
        s.box(px,cy-20,2,36);
        for (int i=0;i<10;++i) s.box(px+2+i,cy-19+(i+f)%8/4,1,11-i);
        oval(s,px,cy+9,3,3);
    } else if (wave) {
        int hand=x+23+f%3;
        int high=cy+5-(f%2)*4;
        s.line(x+14,cy+12,hand,high);
        oval(s,hand,high,4,4);
        s.box(hand-1,high,3,2,false);
        for (int i=-2;i<=2;i+=2) s.dot(hand+i,high-2,false);
    }
    if (laptop) {
        s.box(x-12,cy+6,25,14,false);
        s.border(x-11,cy+7,23,12);
        s.text(x-7,cy+9,f%2 ? ">_" : ">");
        s.box(x-14,cy+19,29,2);
        for (int d:{-1,1}) oval(s,x+13*d,cy+14+((f+d+1)%3),2,2);
    }
    if (style==9) {
        int py=cy+10+(f<4);
        oval(s,x,py+3,10,9,false);
        for (int d:{-1,1}) oval(s,x+3*d,py,4,4);
        for (int i=0;i<9;++i) s.box(x-7+i*7/8,py+1+i,15-2*(i*7/8),1);
        s.dot(x-4,py-1,false);
    }
    if (party) {
        star(s,x-22,cy-13,1+f%3);
        star(s,x+20,cy-15,1+(f+1)%3);
        star(s,x-25,cy+2,2);
    } else if (sleepy) s.text(x+18,cy-15-f,"z");
    if (action==8) s.text(x-30,cy-23,"NTU");
}
}
void Badge::react(int which) {
    if (!db.profile.react && which<8) return;
    reaction=which;
    reactionAt=now;
}
bool Badge::saverOn() const {
    return page==Tagline && db.profile.idle && now-activity>=1000*waits[db.profile.idle];
}
uint32_t Badge::screenPeriod() const {
    if (page!=Tagline || usb.type || usb.pending) return 78;
    if (low || db.profile.power==2) return 400;
    return dim ? 280 : 90;
}
void Badge::drawQr(const Card& card,int slot,const char* value) {
    display.qr(value);
    display.text(67,4,channels[slot]);
    display.text(67,18,card.name);
    display.text(67,30,teams[card.team]);
    display.text(67,44,"UP/DN next");
    display.text(67,56,"BACK exit");
}
void Badge::cycleLink(int dir) {
    for (int i=0;i<6;++i) {
        linkSlot=wrap(linkSlot+dir,6);
        if (!linkSlot) return;
        if (page==MyQr) { if (db.profile.qr(linkSlot)) return; }
        else {
            char value[73];
            cardText.field(2+linkSlot,value,sizeof(value));
            if (*value || (!*cardText.text && linkSlot==5 && *db.contacts[pos[Cards]].link)) return;
        }
    }
}
void Badge::drawContact() {
    if (page==MyQr) return drawQr(db.me,linkSlot,db.profile.qr(linkSlot));
    const auto& card=db.contacts[pos[Cards]];
    char field[73];
    if (offset) {
        cardText.field(linkSlot+2,field,sizeof(field));
        return drawQr(card,linkSlot,linkSlot ? (*field ? field : card.link) : card.name);
    }
    display.header(card.name,teams[card.team]);
    if (detailRow==0) {
        for (int i=0;i<2;++i) {
            cardText.field(i,field,sizeof(field));
            display.center(15+12*i,*field ? field : (i ? teams[card.team] : card.name));
        }
        display.center(39,roles[card.role]);
    } else if (detailRow==1) {
        cardText.field(2,field,sizeof(field));
        if (!*field) copyText(field,"No public status");
        if (strlen(field)>20) { display.center(31,field+20); field[20]=0; }
        display.center(18,field);
    } else {
        int row=0;
        for (int i=1;i<=5;++i) {
            cardText.field(i+2,field,sizeof(field));
            if (*field || (i==5 && !*cardText.text && *card.link)) {
                display.text(2+64*(row%2),14+12*(row/2),channels[i]);
                ++row;
            }
        }
        if (!row) display.center(22,"Handle only");
    }
    display.footer("UP info OK QR DN del");
}
void Badge::drawFace() {
    const auto& p=db.profile;
    uint32_t elapsed=now-homeAt;
    const bool idle=saverOn();
    const bool surprise=reaction && now-reactionAt<4200;
    if (!surprise) reaction=0;
    int layout=p.layout;
    if (layout==5) {
        int index=(elapsed/(p.interval*1000u))%bits(p.screens);
        for (layout=0;layout<5;++layout) if ((p.screens&(1<<layout)) && !index--) break;
    }
    if (idle && (p.saver!=2 || (elapsed/(p.interval*1000u))%2==0)) layout=p.saver==1 ? 3 : 1;
    if (surprise && !idle && layout!=2 && layout!=3) layout=1;
    if (layout==2) return drawQr(db.me,p.primary,p.qr(p.primary));
    if (layout==3 && art) {
        memcpy(display.data,art->frames[art->frame(elapsed)],1024);
        return;
    }
    int drift=int((now/17000)%3)-1;
    const char* label=*p.name ? p.name : db.me.name;
    char text[48];
    if (layout==1) {
        bool solo=idle && !p.showName;
        uint32_t tempo=tempos[p.cadence];
        if (tempo && (low || p.power==2)) tempo=650;
        if (tempo && (p.mood==1 || p.mood==5 || p.mood==7)) tempo+=130;
        if (tempo && (p.mood==2 || p.mood==6)) tempo-=40;
        int frame=tempo ? int(now/tempo) : 8;
        int action=reaction;
        const int routines[]={2,0,8,2,3,0,1,0};
        if (!action && tempo && frame%44<6) action=routines[p.mood];
        if (p.react && idle && db.used>=10 && (frame%83)<5) action=9;
        bool tired=p.react && (low || (idle && now-activity>180000) || (p.mood==1 && frame%40<20));
        lion(display,solo?64+drift:30,34+drift,p.costume,frame,action,tired);
        if (solo) return;
        const char* replies[]={moods[p.mood],"New pal!","Hello!","Victory!","Again?","Unlocked","Flag!","","Go Lions","Royal cub"};
        display.text(66,5,tired ? "Resting" : replies[action]);
        snprintf(text,sizeof(text),"%.10s",label);
        display.text(66,20,text);
        if (strlen(label)>10) display.text(66,30,label+10);
        snprintf(text,sizeof(text),"%d XP",db.xp());
        display.text(66,43,text);
        display.progress(66,54,58,db.xp()%25,25);
        return;
    }
    if (hw.hw.percent>=0) snprintf(text,sizeof(text),"%d%%",hw.hw.percent);
    else copyText(text,"--%");
    display.header("SentCTF",text);
    display.center(15+drift,label,strlen(label)>10 ? 1 : 2);
    if (layout==4) {
        snprintf(text,sizeof(text),"%.20s",p.status);
        display.center(32+drift,*text ? text : db.me.name);
        if (strlen(p.status)>20) display.center(43+drift,p.status+20);
    } else {
        snprintf(text,sizeof(text),"%s / %s",teams[db.me.team],roles[db.me.role]);
        display.center(33+drift,*p.teamName ? p.teamName : text);
        snprintf(text,sizeof(text),"%u met  %d/%d flags",unsigned(db.used),bits(db.solved),challengeCount);
        display.center(44+drift,text);
    }
    display.footer(!hw.hw.disk ? "Storage offline" : low ? "Low battery!" : layout==3 ? "Load art via Studio" : "UP QR  OK menu  DN +");
}
}  // namespace sent
