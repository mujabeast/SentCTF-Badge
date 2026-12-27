#include "board.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_wifi.h>
#include <ping/ping_sock.h>
#include <NimBLEDevice.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>

namespace sent {
namespace {
// Only fixed-size statistics cross the callback boundary. No advertisement
// addresses, Wi-Fi payloads, device names or packet traces are retained.
portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
struct Window {
    uint16_t patterns[256]{};
    int adverts=0,peak=0,signal[4]{},frames[11]{};
} window;
uint32_t sampleAt=0, hopAt=0, joinAt=0;
int channel=1;
class Observer final : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* d) override {
        const auto& v=d->getPayload();
        unsigned bucket=crc32(v.data(),v.size())&255;
        portENTER_CRITICAL(&mux);
        ++window.adverts;
        window.peak=std::max(window.peak,int(++window.patterns[bucket]));
        portEXIT_CRITICAL(&mux);
    }
} observer;
void aggregate(void* data,wifi_promiscuous_pkt_type_t type) {
    if (!data || type==WIFI_PKT_MISC) return;
    const auto& h=static_cast<wifi_promiscuous_pkt_t*>(data)->rx_ctrl;
    const int c=h.channel, r=h.rssi;
    if (c<1 || c>11) return;
    portENTER_CRITICAL(&mux);
    ++window.frames[c-1];
    ++window.signal[r<-80?0:r<-65?1:r<-50?2:3];
    portEXIT_CRITICAL(&mux);
}
bool survey(bool wifi) {
    window=Window{};
    if (!NimBLEDevice::init("SentCTF observer")) return false;
    auto* scan=NimBLEDevice::getScan();
    if (!scan) return false;
    scan->setScanCallbacks(&observer,true);
    scan->setMaxResults(0);
    scan->setActiveScan(false);
    scan->setInterval(100);
    scan->setWindow(wifi?35:92);
    if (!scan->start(0)) return false;
    hopAt=sampleAt=millis();
    channel=1;
    if (!wifi) return true;
    return WiFi.mode(WIFI_STA) && esp_wifi_set_channel(channel,WIFI_SECOND_CHAN_NONE)==ESP_OK &&
        esp_wifi_set_promiscuous_rx_cb(aggregate)==ESP_OK && esp_wifi_set_promiscuous(true)==ESP_OK;
}
void pollStats(Telemetry& t,uint32_t ms,bool wifi) {
    if (wifi && ms-hopAt>=160) {
        int next=channel%11+1;
        int hits;
        portENTER_CRITICAL(&mux);
        hits=window.frames[channel-1];
        window.frames[channel-1]=0;
        portEXIT_CRITICAL(&mux);
        t.channels[channel-1]=hits*1000/(ms-hopAt);
        if (esp_wifi_set_channel(next,WIFI_SECOND_CHAN_NONE)!=ESP_OK) t.failed=true;
        hopAt=ms;
        channel=next;
    }
    if (ms-sampleAt<1000) return;
    portENTER_CRITICAL(&mux);
    t.adverts=window.adverts*1000/(ms-sampleAt);
    t.repeats=window.peak*1000/(ms-sampleAt);
    memcpy(t.signal,window.signal,sizeof(t.signal));
    memset(window.signal,0,sizeof(window.signal));
    memset(window.patterns,0,sizeof(window.patterns));
    window.adverts=window.peak=0;
    portEXIT_CRITICAL(&mux);
    ++t.bucket;
    sampleAt=ms;
}
// Espressif esp-csi csi_recv_router approach: inbound OFDM responses
// from the associated AP. The tripwire AP is the other consenting badge.
struct Iq { int8_t data[128]; uint32_t when; };
QueueHandle_t samples=nullptr;
uint8_t source[6]{};
esp_ping_handle_t pingSession=nullptr;
bool csiOn=false;
void collect(void*,wifi_csi_info_t* info) {
    if (!info || !info->buf || info->len<128 || memcmp(info->mac,source,6)) return;
    Iq sample;
    sample.when=millis();
    memcpy(sample.data,info->buf,sizeof(sample.data));
    portENTER_CRITICAL(&mux);
    if (samples) xQueueSend(samples,&sample,0);
    portEXIT_CRITICAL(&mux);
}
bool enableCsi() {
    wifi_ap_record_t ap{};
    if (esp_wifi_sta_get_ap_info(&ap)!=ESP_OK) return false;
    memcpy(source,ap.bssid,6);
    samples=xQueueCreate(6,sizeof(Iq));
    if (!samples) return false;
    wifi_csi_config_t cfg{};
    cfg.lltf_en=true;
    cfg.channel_filter_en=true;
    cfg.ltf_merge_en=true;
    if (esp_wifi_set_ps(WIFI_PS_NONE)!=ESP_OK || esp_wifi_set_csi_config(&cfg)!=ESP_OK ||
        esp_wifi_set_csi_rx_cb(collect,nullptr)!=ESP_OK || esp_wifi_set_csi(true)!=ESP_OK) return false;
    csiOn=true;
    esp_ping_config_t ping=ESP_PING_DEFAULT_CONFIG();
    ping.count=ESP_PING_COUNT_INFINITE;
    ping.interval_ms=50;
    ping.timeout_ms=45;
    ping.data_size=192;
    IP_ADDR4(&ping.target_addr,0,0,0,0);
    ip4_addr_set_u32(ip_2_ip4(&ping.target_addr),uint32_t(WiFi.gatewayIP()));
    esp_ping_callbacks_t cb{};
    return esp_ping_new_session(&ping,&cb,&pingSession)==ESP_OK && esp_ping_start(pingSession)==ESP_OK;
}
// Training lamp: one WPA2 station, one fixed demo service and a one-use
// appliance challenge. The endpoint never accepts a generic URL or address.
constexpr uint16_t port=42137;
WiFiUDP socketLamp;
constexpr char tripName[]="SCTF-Wire-1", lampName[]="SCTF-Lamp-1";
struct Frame {
    char magic[4]={'S','L','P','1'};
    uint8_t type=0, value=0, secure=0, reserved=0, nonce[16]{}, tag[32]{};
};
static_assert(sizeof(Frame)==56,"Lamp wire layout");
uint8_t secret[16]{}, challenge[16]{};
bool socketReady=false;
uint32_t lampDue=0, lampLast=0, fresh=0, pendingSince=0;
void renew() {
    esp_fill_random(challenge,sizeof(challenge));
    fresh=millis();
}
bool tag(const Frame& f,uint8_t* out) {
    auto* md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    return md && !mbedtls_md_hmac(md,secret,sizeof(secret),reinterpret_cast<const uint8_t*>(&f),offsetof(Frame,tag),out);
}
bool verified(const Frame& f) {
    uint8_t check[32];
    if (!tag(f,check)) return false;
    volatile unsigned diff=0;
    for (int i=0;i<32;++i) diff|=check[i]^f.tag[i];
    return diff==0;
}
bool writeFrame(IPAddress dst,Frame& f) {
    return socketLamp.beginPacket(dst,port) && socketLamp.write(reinterpret_cast<uint8_t*>(&f),sizeof(f))==sizeof(f)
        && socketLamp.endPacket();
}
void pollLamp(bool host,Telemetry& t,uint32_t ms) {
    if (!socketReady) {
        socketReady=socketLamp.begin(port);
        if (!socketReady) { t.failed=true; return; }
        lampDue=lampLast=ms;
        if (host) renew();
    }
    if (host && ms-fresh>6000) renew();
    if (!host && due(ms,lampDue)) {
        Frame hello;
        writeFrame(WiFi.gatewayIP(),hello);
        lampDue=ms+800;
    }
    if (!host && ms-lampLast>2500) t.linked=false;
    if (!host && t.result==3 && ms-pendingSince>1800) t.result=4;
    if (!host && ms-lampLast>15000) t.failed=true;
    int len=socketLamp.parsePacket();
    if (!len) return;
    Frame in;
    auto addr=socketLamp.remoteIP();
    if (len!=sizeof(in) || socketLamp.remotePort()!=port || (!host && addr!=WiFi.gatewayIP())) {
        socketLamp.flush();
        return;
    }
    if (socketLamp.read(reinterpret_cast<uint8_t*>(&in),sizeof(in))!=sizeof(in) || memcmp(in.magic,"SLP1",4)) return;
    if (host && (in.type==0 || in.type==2)) {
        Frame response;
        response.type=1;
        response.secure=t.secure;
        if (in.type==2) {
            bool ok=in.value<=4 && !memcmp(in.nonce,challenge,16) &&
                (!t.secure || (in.secure==1 && t.haveSecret && verified(in)));
            if (ok) t.colour=in.value;
            t.result=response.value=ok?1:2;
            renew();
        }
        memcpy(response.nonce,challenge,16);
        if (t.secure && !tag(response,response.tag)) { t.failed=true; return; }
        writeFrame(addr,response);
    } else if (!host && in.type==1 && in.secure<=1 && in.value<=2) {
        if (in.secure && t.haveSecret && !verified(in)) {
            t.linked=false;
            t.result=2;
            t.secure=true;
            return;
        }
        if (in.secure!=t.secure) t.result=0;
        t.linked=true;
        t.secure=in.secure;
        lampLast=ms;
        memcpy(challenge,in.nonce,16);
        if (in.value) t.result=in.value;
    }
}
}
bool Board::startLab() {
    WiFi.setAutoReconnect(false);
    if (active==Radio::Monitor || active==Radio::Survey) return survey(active==Radio::Survey);
    joinAt=millis();
    if (active==Radio::WireTx || active==Radio::Appliance) {
        if (!WiFi.mode(WIFI_AP)) return false;
        snprintf(airLab.code,sizeof(airLab.code),"%08u",unsigned(esp_random()%100000000));
        return WiFi.softAP(active==Radio::WireTx?tripName:lampName,airLab.code,pins::eventChannel,0,1);
    }
    return WiFi.mode(WIFI_STA);
}
bool Board::setupLab(const char* name,const char* value) {
    if (active==Radio::Router) return WiFi.begin(name,value)!=WL_CONNECT_FAILED;
    if ((active==Radio::Controller || active==Radio::WireRx) && !strcmp(name,"join"))
        return WiFi.begin(active==Radio::WireRx?tripName:lampName,value,pins::eventChannel)!=WL_CONNECT_FAILED;
    if ((active!=Radio::Appliance && active!=Radio::Controller) || strcmp(name,"key") || strlen(value)!=32) return false;
    uint8_t input[16]{};
    for (int i=0;i<32;++i) {
        const char* alphabet="0123456789abcdef";
        const auto* hex=strchr(alphabet,tolower(value[i]));
        if (!hex) { mbedtls_platform_zeroize(input,sizeof(input)); return false; }
        input[i/2]=(input[i/2]<<4)|(hex-alphabet);
    }
    memcpy(secret,input,16);
    mbedtls_platform_zeroize(input,sizeof(input));
    airLab.haveSecret=true;
    if (active==Radio::Appliance) renew();
    return true;
}
void Board::lampAction(uint8_t value) {
    auto& t=airLab;
    if (active==Radio::Appliance && value==5 && t.haveSecret) {
        t.secure=!t.secure;
        t.result=t.colour=0;
        renew();
    } else if (active==Radio::Controller && value<=4 && t.linked && socketReady) {
        Frame cmd;
        cmd.type=2;
        cmd.value=value;
        cmd.secure=t.secure;
        memcpy(cmd.nonce,challenge,16);
        if (t.secure && t.haveSecret && !tag(cmd,cmd.tag)) { t.failed=true; return; }
        pendingSince=millis();
        t.result=writeFrame(WiFi.gatewayIP(),cmd)?3:2;
    }
}
void Board::pollLab(Badge& app) {
    auto& t=airLab;
    uint32_t ms=millis();
    if (active==Radio::Monitor || active==Radio::Survey) {
        pollStats(t,ms,active==Radio::Survey);
        return;
    }
    bool host=active==Radio::WireTx || active==Radio::Appliance;
    if (host) {
        t.linked=WiFi.softAPgetStationNum()>0;
        if (active==Radio::Appliance) pollLamp(true,t,ms);
        return;
    }
    if (WiFi.status()!=WL_CONNECTED || !uint32_t(WiFi.gatewayIP())) {
        if (ms-joinAt>20000 || csiOn || socketReady) t.failed=true;
        t.linked=false;
        return;
    }
    if (active==Radio::Controller) { pollLamp(false,t,ms); return; }
    if (!csiOn && !enableCsi()) { t.failed=true; return; }
    t.linked=true;
    Iq sample;
    for (int i=0;i<6 && xQueueReceive(samples,&sample,0)==pdTRUE;++i) app.toolsLab().csi(sample.data,sample.when);
}
void Board::stopLab() {
    if (active==Radio::Monitor || active==Radio::Survey) {
        if (active==Radio::Survey) {
            esp_wifi_set_promiscuous(false);
            esp_wifi_set_promiscuous_rx_cb(nullptr);
        }
        if (NimBLEDevice::isInitialized()) {
            if (auto* scan=NimBLEDevice::getScan()) scan->stop();
            NimBLEDevice::deinit(true);
        }
    }
    if (socketReady) socketLamp.stop();
    socketReady=false;
    mbedtls_platform_zeroize(secret,sizeof(secret));
    mbedtls_platform_zeroize(challenge,sizeof(challenge));
    if (pingSession) {
        esp_ping_stop(pingSession);
        esp_ping_delete_session(pingSession);
        pingSession=nullptr;
    }
    if (samples) {
        esp_wifi_set_csi(false);
        esp_wifi_set_csi_rx_cb(nullptr,nullptr);
        portENTER_CRITICAL(&mux);
        auto old=samples;
        samples=nullptr;
        portEXIT_CRITICAL(&mux);
        vQueueDelete(old);
        csiOn=false;
    }
    if (active!=Radio::Monitor) WiFi.mode(WIFI_OFF);
    memset(airLab.code,0,sizeof(airLab.code));
    airLab.haveSecret=false;
}
} // namespace sent
