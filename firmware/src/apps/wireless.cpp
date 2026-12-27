#include "suite.h"
#include <cmath>
namespace sent {
namespace {
constexpr int thresholds[]={20,40,80,160,320};
constexpr const char* hues[]={"OFF","Red","Green","Blue","White"};
void append(uint8_t* a,int x) {
    memmove(a,a+1,61);
    a[61]=std::clamp(x,0,100);
}
void trace(Screen& s,const uint8_t* y,int base,int height) {
    for (int i=1;i<62;++i) s.line(2*i,base-y[i-1]*height/100,2*i+2,base-y[i]*height/100);
}
}
// LLTF amplitude shape, not RSSI. Discard DC, edge bins and first invalid word.
void Motion::add(const int8_t* iq,uint32_t ms,int sensitivity) {
    if (samples && ms-last<32) return;
    float a[48],sum=0;
    for (int i=0;i<48;++i) {
        int j=2*(i<24?i+2:i+15);
        float x=iq[j], y=iq[j+1];
        sum+=(a[i]=sqrtf(x*x+y*y));
    }
    if (sum<48) return;
    if (!samples || ms-last>1000) {
        samples=frames=fps=high=intensity=0;
        filtered=mean=variance=0;
        ready=alarm=false;
        first=window=ms;
    }
    last=ms;
    ++frames;
    if (ms-window>=1000) {
        fps=int(1000u*frames/(ms-window));
        frames=0;
        window=ms;
    }
    float difference=0;
    for (int i=0;i<48;++i) {
        a[i]*=48/sum;
        if (!samples) slow[i]=a[i];
        difference+=fabsf(a[i]-slow[i]);
        slow[i]+=0.085f*(a[i]-slow[i]);
    }
    difference/=48;
    ++samples;
    if (!ready) {
        float d=difference-mean;
        mean+=d/samples;
        variance+=d*(difference-mean);
        ready=ms-first>=6000 && samples>=60;
        if (ready) variance=sqrtf(variance/(samples-1));
        return;
    }
    const float noise=std::max(0.015f,variance*2.5f);
    float score=std::max(0.f,difference-mean-noise*0.55f)*sensitivity*4/(noise+0.02f);
    filtered+=0.32f*(std::min(score,100.f)-filtered);
    intensity=int(filtered+0.5f);
    append(trace,intensity);
    high=intensity>=48?std::min(4,high+1):0;
    if (intensity>=32) lastMotion=ms;
    if (!alarm && high>=3) {
        alarm=true;
        for (int i=3;i>0;--i) events[i]=events[i-1];
        events[0]=ms;
        ++total;
    }
    if (alarm && ms-lastMotion>=900 && intensity<18) alarm=false;
}
void Suite::keyAir(Key k) {
    auto& t=io.airLab;
    bool dir=k==Up || k==Down;
    int step=k==Up?1:-1;
    if (app==Spam || app==Dash) {
        if (dir && app==Spam) cfg.warning=wrap(cfg.warning+step,5);
        if (dir && app==Dash) view=wrap(view+step,3);
        if (k==Ok) {
            if (mode!=Radio::Off) start(Radio::Off);
            else { bucket=0; start(app==Spam?Radio::Monitor:Radio::Survey); }
        }
        return;
    }
    if (mode==Radio::Off) {
        if (app==Radar) {
            if (k==Ok) notify("USB: wifi SSID|PASS");
            return;
        }
        if (phase==2) {
            if (dir) pin[cursor]=char('0'+wrap(pin[cursor]-'0'+step,10));
            if (k==LongUp) cursor=wrap(cursor-1,8);
            if (k==Ok && ++cursor==8) {
                cursor=0;
                if (start(app==Trip?Radio::WireRx:Radio::Controller) && io.setupLab("join",pin)) phase=0;
                else { start(Radio::Off); notify("Join failed"); }
            }
        } else {
            if (dir) view=!view;
            if (k==Ok && !view) phase=2;
            else if (k==Ok) start(app==Trip?Radio::WireTx:Radio::Appliance);
        }
        return;
    }
    if (app==Playground) {
        if (mode==Radio::Appliance) {
            if (k==Ok && t.haveSecret) io.lampAction(5);
            else if (k==Ok) notify("Set USB key first");
        } else {
            if (dir) colour=wrap(colour+step,5);
            if (k==Ok && t.linked) io.lampAction(colour);
            if (k==LongOk && t.linked) io.lampAction(0);
        }
        return;
    }
    if (k==Ok) {
        start(Radio::Off);
        phase=view=cursor=0;
        copyText(pin,"00000000");
        motion=Motion{};
        return;
    }
    if (mode==Radio::WireTx) return;
    if (dir) cfg.sensitivity=1+wrap(cfg.sensitivity-1+step,9);
    if (k==LongOk) { motion=Motion{}; phase=0; notify("Recalibrating"); }
    if (k==LongUp || k==LongDown) phase=!phase;
}
void Suite::tickAir() {
    auto& t=io.airLab;
    if (mode==Radio::Off) return;
    if (t.failed) {
        start(Radio::Off);
        phase=view=cursor=0;
        copyText(pin,"00000000");
        motion=Motion{};
        notify("Link error - retry");
        return;
    }
    if ((app==Spam || app==Dash) && t.bucket!=bucket) {
        bucket=t.bucket;
        int limit=thresholds[cfg.warning];
        int status=(t.adverts>=limit || (baseline>5 && t.adverts>baseline*4 && t.adverts>=limit/2))?1:
            (t.repeats>=limit/4 && t.repeats*2>=t.adverts)?2:0;
        if (status && status!=anomaly) ++alarmCount;
        anomaly=status;
        baseline=(baseline*7+t.adverts)/8;
        append(trend,t.adverts*100/limit);
    }
}
bool Suite::lineAir(const char* line) {
    if (app==Radar && !strncmp(line,"wifi ",5)) {
        const char* bar=strchr(line+5,'|');
        if (!bar || bar==line+5 || bar-line>37 || strlen(bar+1)<8 || strlen(bar+1)>63 || mode!=Radio::Off) {
            io.print("ERR stop first; wifi SSID|password (WPA2)\n");
            return true;
        }
        char name[33]{};
        memcpy(name,line+5,bar-line-5);
        if (start(Radio::Router) && io.setupLab(name,bar+1)) { phase=0; motion=Motion{}; }
        else { start(Radio::Off); notify("Router unavailable"); }
        return true;
    }
    if (app==Playground && mode!=Radio::Off && !strncmp(line,"lampkey ",8)) {
        if (!io.setupLab("key",line+8)) io.print("ERR key: 32 hex digits\n");
        else io.print("Session key accepted\n");
        return true;
    }
    return false;
}
void Suite::drawAir(Screen& s) {
    char b[64];
    auto& t=io.airLab;
    if (app==Dash || app==Spam) {
        s.header(app==Spam?"BLE rates":"Packet activity",mode==Radio::Off?"STOP":"LIVE");
        if (app==Spam) {
            snprintf(b,sizeof(b),"%d/s lim%d  #%d",t.adverts,thresholds[cfg.warning],alarmCount);
            s.text(2,14,b);
            trace(s,trend,39,15);
            s.center(44,anomaly==1?"Fast rise / high rate":anomaly?"Same ad repeated":"No rate warning");
        } else if (!view) {
            int peak=1, best=0, cost=2147483647;
            for (auto n:t.channels) peak=std::max(peak,n);
            for (int i=0;i<11;++i) {
                int h=1+24*t.channels[i]/peak;
                s.box(4+11*i,39-h,8,h);
                if (i%5==0) {
                    int score=0;
                    for (int j=0;j<11;++j) score+=t.channels[j]*std::max(0,5-abs(i-j));
                    if (score<cost) { cost=score; best=i+1; }
                }
            }
            snprintf(b,sizeof(b),"Ch 1-11    try %d",best);
            s.text(1,43,t.bucket<3?"Ch 1-11 sampling":peak<=1?"No packets yet":b);
        } else if (view==1) {
            snprintf(b,sizeof(b),"BLE %d ads/s",t.adverts);
            s.center(16,b);
            trace(s,trend,49,22);
        } else {
            const char* level[]={"<-80","-80..-66","-65..-51",">=-50"};
            int peak=1;
            for (auto n:t.signal) peak=std::max(peak,n);
            for (int i=0;i<4;++i) {
                s.text(1,13+10*i,level[i]);
                s.box(55,14+10*i,70*t.signal[i]/peak,5);
            }
        }
        s.footer(mode==Radio::Off?"OK resume":app==Spam?"U/D limit  OK pause":"U/D view  OK pause");
        return;
    }
    if (mode==Radio::Off) {
        drawTitle(s,"");
        if (app==Radar) {
            s.center(16,"Own 2.4 GHz router");
            s.center(29,"USB: wifi SSID|PASS");
            s.center(42,"Session only");
            s.footer("Send to start sensing");
        } else if (phase==2) {
            s.center(14,"Pair: enter code");
            s.center(27,pin,2);
            s.box(16+cursor*12,44,10,2);
            s.footer("U/D digit  OK next");
        } else {
            s.center(14,"Own devices only");
            s.center(28,app==Trip?(view?"Transmit":"Sense / receive"):(view?"Training lamp":"Lamp controller"));
            s.center(42,"UP/DN change role");
            s.footer("OK consent  BACK exit");
        }
    } else if (app==Playground) {
        bool host=mode==Radio::Appliance;
        s.header(host?"RGB lamp":"Lamp pad",t.secure?"AUTH":"TRAIN");
        if (host && !t.linked) snprintf(b,sizeof(b),"Pair code %s",t.code);
        else snprintf(b,sizeof(b),"%s / %s",t.linked?"Linked":"Joining",hues[(host?t.colour:colour)%5]);
        s.center(15,b);
        s.center(27,t.result==4?"No response":t.result==1?"Access granted":t.result==2?"Access denied":t.result==3?"Waiting for reply":"SentCTF appliance");
        s.center(40,t.secure?(t.result==1?"Auth lesson complete":"HMAC required"):"No app authentication");
        s.footer(host?(t.haveSecret?"OK switch security":"USB: lampkey 32hex"):"U/D colour  OK send");
    } else if (mode==Radio::WireTx) {
        s.header("Tripwire TX",t.linked?"ACTIVE":"PAIR");
        s.center(16,t.linked?"Paired - sending":"Receiver code");
        s.center(30,t.linked?"TX ON":t.code,2);
        s.footer("OK stop");
    } else if (phase==1) {
        s.header("Sensing / log",motion.live(now)?"LIVE":"NO CSI");
        for (unsigned i=0;i<std::min(4u,motion.total);++i) {
            snprintf(b,sizeof(b),"#%u   %us ago",unsigned(motion.total-i),unsigned((now-motion.events[i])/1000));
            s.text(1,13+i*10,b);
        }
        s.footer("Hold U/D return");
    } else {
        auto& m=motion;
        bool live=m.live(now);
        s.header(app==Trip?"Tripwire RX":"Radar CSI",!t.linked?"JOIN":!live?"NO CSI":!m.ready?"CAL":m.alarm?"ALARM":"SENSING");
        if (!t.linked || !live) {
            s.center(19,t.linked?"Waiting for CSI":"Connecting...");
            s.center(35,"No motion estimate");
        } else if (!m.ready) {
            snprintf(b,sizeof(b),"Stay still  %us",unsigned(6-std::min(6u,(now-m.first)/1000)));
            s.center(20,b);
            s.progress(6,36,116,std::min(6000,std::min(m.samples*100,int(now-m.first))),6000);
        } else {
            snprintf(b,sizeof(b),"%d/100 S%u %d fps",m.intensity,cfg.sensitivity,m.fps);
            s.text(1,13,b);
            trace(s,m.trace,40,17);
            if (m.lastMotion) snprintf(b,sizeof(b),"#%u   last %us",unsigned(m.total),unsigned((now-m.lastMotion)/1000));
            else copyText(b,"No movement yet");
            s.text(1,44,b);
        }
        s.footer("OK stop HOLD recal");
    }
}
} // namespace sent
