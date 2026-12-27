#include "board.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiUdp.h>
#include <lwip/sockets.h>
#include "apps/portal.h"
#include <esp_wifi.h>
#include <esp_now.h>
#include <NimBLEDevice.h>
#include <memory>
#include <new>

namespace sent {
namespace {
const uint8_t everyone[6] = {255, 255, 255, 255, 255, 255};
constexpr const char* roomUuid = "48354f31-b9e8-4500-9988-4e560118ee41";
constexpr const char* puzzleUuid = "48354f32-b9e8-4500-9988-4e560118ee41";
constexpr const char* noteUuid = "48354f33-b9e8-4500-9988-4e560118ee41";

// Radio callbacks copy bounded data into a queue. UI / file / driver calls run only on the app task.
struct AirEvent {
    enum Type : uint8_t { Datagram, Count, Note } type;
    Peer mac;
    uint8_t data[wireBytes];
    int signal;
};
QueueHandle_t pending = nullptr;
bool nowUp = false;
Peer paired{};
bool havePeer = false;
std::unique_ptr<WebServer> trail;

// Dedicated, short-lived AP. Separate from the Trail puzzle and its POST handler.
// One associated guest. Only the local welcome page is served; no upstream route.
class LionPortal {
    WiFiUDP dns;
    WiFiServer http{80,3};
    WiFiClient guest;
    portal::Request request{};
    uint32_t until=0;
    bool serving=false;
    char header[320]{};
    const char* body=nullptr;
    size_t headerBytes=0, offset=0, remaining=0;

    void finish() {
        guest.stop();
        serving=false;
        request={};
        body=nullptr;
        headerBytes=offset=remaining=0;
    }
    void resolve() {
        const int count=dns.parsePacket();
        if (count<=0) return;
        uint8_t packet[528];
        if (count>512 || dns.read(packet,count)!=count) {
            dns.flush();
            return;
        }
        const auto bytes=portal::dnsReply(packet,size_t(count),sizeof(packet));
        if (bytes && dns.beginPacket(dns.remoteIP(),dns.remotePort())) {
            dns.write(packet,bytes);
            dns.endPacket();
        }
    }
    void prepare(portal::Response action) {
        using portal::Response;
        const bool page=action==Response::Page || action==Response::Head;
        const bool redirect=action==Response::Redirect;
        const int n=snprintf(header,sizeof(header),
            "HTTP/1.1 %s\r\n%sContent-Type: text/html; charset=utf-8\r\n"
            "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
            "X-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n"
            "Content-Length: %u\r\nConnection: close\r\n\r\n",
            page?"200 OK":redirect?"302 Found":"400 Bad Request",
            redirect?"Location: http://192.168.4.1/\r\n":"",
            page?unsigned(sizeof(portal::page)-1):0u);
        if (n<=0 || size_t(n)>=sizeof(header)) {
            finish();
            return;
        }
        request={};
        body=action==Response::Page?portal::page:nullptr;
        headerBytes=size_t(n);
        remaining=headerBytes+(body?sizeof(portal::page)-1:0);
    }
public:
    bool begin(Sensors& h) {
        WiFi.setAutoReconnect(false);
        const IPAddress address(192,168,4,1);
        if (!WiFi.mode(WIFI_AP)) return false;
        snprintf(h.apName,sizeof(h.apName),"SentCTF-%04X",unsigned(esp_random()&0xffffu));
        // Random per session, easy to enter on phones, never reuse badge/profile data.
        constexpr char alphabet[]="abcdefghijkmnpqrstuvwxyz23456789";
        static_assert(sizeof(alphabet)==33);
        for (int i=0;i<10;++i) h.apKey[i]=alphabet[esp_random()&31];
        h.apKey[10]=0;
        if (!WiFi.softAP(h.apName,h.apKey,pins::eventChannel,0,1) ||
            !WiFi.softAPConfig(address,address,IPAddress(255,255,255,0)) ||
            !dns.begin(53)) return false;
        http.begin();
        return bool(http);
    }
    void stop() {
        finish();
        http.end();
        dns.stop();
    }
    void poll() {
        resolve();
        if (!serving) {
            guest=http.available();
            if (!guest) return;
            serving=true;
            until=millis()+2500;
        }
        if (due(millis(),until) || !guest.connected()) {
            finish();
            return;
        }
        if (!remaining) {
            uint8_t bytes[512];
            const int n=guest.read(bytes,sizeof(bytes));
            for (int i=0;i<n;++i) {
                const auto action=request.feed(char(bytes[i]));
                if (action==portal::Response::Waiting) continue;
                prepare(action);
                break;
            }
        }
        if (!remaining) return;
        // Never wait on a slow phone: process one bounded write per loop.
        const bool headers=offset<headerBytes;
        const char* data=headers?header+offset:body+(offset-headerBytes);
        const size_t count=std::min<size_t>(1200,headers?headerBytes-offset:remaining);
        const int sentBytes=::send(guest.fd(),data,count,MSG_DONTWAIT);
        if (sentBytes<0 && (errno==EAGAIN || errno==EWOULDBLOCK)) return;
        if (sentBytes<=0) {
            finish();
            return;
        }
        offset+=size_t(sentBytes);
        remaining-=size_t(sentBytes);
        if (!remaining) finish();
    }
};
std::unique_ptr<LionPortal> lion;


void onDatagram(const uint8_t* mac, const uint8_t* buff, int n) {
    if (!pending || !mac || !buff || n != wireBytes || memcmp(buff, "SCTF\2", 5)) return;
    AirEvent item{};
    item.type = AirEvent::Datagram;
    memcpy(item.mac.addr, mac, 6);
    memcpy(item.data, buff, sizeof(item.data));
    xQueueSend(pending, &item, 0);
}

bool addPeer(const uint8_t* mac) {
    esp_now_peer_info_t entry{};
    memcpy(entry.peer_addr, mac, 6);
    entry.channel = pins::eventChannel;
    entry.ifidx = WIFI_IF_STA;
    entry.encrypt = false;
    return esp_now_is_peer_exist(mac) || esp_now_add_peer(&entry) == ESP_OK;
}

class Participants final : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* device) override {
        if (!pending || !device->haveServiceData()) return;
        const std::string value = device->getServiceData(NimBLEUUID(roomUuid));
        if (value.size() != 5 || value[0] != 1 || uint8_t(value[4]) >= 4) return;
        AirEvent item{};
        item.type = AirEvent::Count;
        memcpy(item.data, value.data(), 5);
        item.signal = device->getRSSI();
        xQueueSend(pending, &item, 0);
    }
} participants;

class BlueNote final : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* ch, NimBLEConnInfo&) override {
        const auto value = ch->getValue();
        if (!pending || !value.length() || value.length() > 12) return;
        AirEvent item{};
        item.type = AirEvent::Note;
        for (unsigned i = 0; i < value.length(); ++i) {
            uint8_t c = value.data()[i];
            if (c < 'A' || c > 'Z') return;
            item.data[i] = c;
        }
        xQueueSend(pending, &item, 0);
    }
} blueNote;

bool startBle(Radio mode, uint32_t token, uint8_t team) {
    char name[16];
    snprintf(name, sizeof(name), "Sent-%05lX", (unsigned long)token);
    if (!NimBLEDevice::init(name)) return false;
    auto* adv = NimBLEDevice::getAdvertising();
    if (!adv) return false;
    if (mode == Radio::Blue) {
        auto* server = NimBLEDevice::createServer();
        if (!server) return false;
        auto* service = server->createService(puzzleUuid);
        if (!service) return false;
        auto* ch = service->createCharacteristic(noteUuid, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE, 20);
        if (!ch) return false;
        ch->setValue("Dawn Echo Night");
        ch->setCallbacks(&blueNote);
        server->advertiseOnDisconnect(true);
        if (!server->start()) return false;
        adv->enableScanResponse(true);
        return adv->addServiceUUID(puzzleUuid) && adv->setName(name) && adv->start();
    }
    const uint8_t publicTag[5] = {1, uint8_t(token), uint8_t(token >> 8), uint8_t(token >> 16), team};
    if (!adv->setConnectableMode(BLE_GAP_CONN_MODE_NON) ||
        !adv->setServiceData(NimBLEUUID(roomUuid), publicTag, sizeof(publicTag))) return false;
    adv->setMinInterval(480);
    adv->setMaxInterval(640);
    if (!adv->start()) return false;
    auto* room = NimBLEDevice::getScan();
    if (!room) return false;
    room->setScanCallbacks(&participants, true);
    room->setActiveScan(false);
    room->setMaxResults(0);
    room->setInterval(420);
    room->setWindow(128);
    return room->start(0);
}

static const char mapPage[] = R"html(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SentCTF / Trail map</title><style>
body{background:#201616;color:#ffecc6;max-width:31rem;margin:8vh auto;padding:0 1rem;font:18px system-ui;line-height:1.5}
pre{color:#382219;background:#ffcc87;letter-spacing:.1em;padding:1.25rem;font:bold 1.5rem monospace;border-radius:16px}
button{font:inherit;color:#251610;border:none;border-radius:25px;padding:.55rem 1rem;margin:.2rem;background:#8cd7c4}
</style><small>SENTCTF &nbsp; / &nbsp; 09</small><h1>The ranger's trail</h1>
<p>Start on the star. Move east, south, west, west, north. Keep only the letters from steps 1, 3 and 5.</p>
<pre>P  *  M<br>L  A  T<br>W  O  S</pre><form action="/walk" method="post">
<button name="trail" value="mat">MAT</button><button name="trail" value="map">MAP</button>
<button name="trail" value="pal">PAL</button></form><p>Offline puzzle. No login needed.</p></html>)html";

bool startTrail(Sensors& h, uint32_t token) {
    snprintf(h.apName, sizeof(h.apName), "SentMap-%05lX", (unsigned long)token);
    snprintf(h.apKey, sizeof(h.apKey), "cub-%06lu", (unsigned long)(esp_random() % 1000000));
    h.webSolved = false;
    if (!WiFi.mode(WIFI_AP) || !WiFi.softAP(h.apName, h.apKey, pins::eventChannel, 0, 1)) return false;
    trail.reset(new(std::nothrow) WebServer(80));
    if (!trail) return false;
    trail->on("/", HTTP_GET, []() {
        trail->sendHeader("Cache-Control", "no-store");
        trail->send(200, "text/html", mapPage);
    });
    trail->on("/walk", HTTP_POST, [&h]() {
        if (trail->args() != 1 || trail->arg("trail") != "map") {
            trail->send(200, "text/html", "<p>Check the step numbers. <a href='/'>Try again</a>.</p>");
            return;
        }
        trail->send(200, "text/plain", "Trail completed! See your badge. This hotspot will close.");
        h.webSolved = true;
    });
    trail->onNotFound([]() { trail->send(404, "text/plain", "Open / to start the trail."); });
    trail->begin();
    return true;
}
}  // namespace

void Board::radioStop() {
    if (active==Radio::Portal) {
        if (lion) lion->stop();
        lion.reset();
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
        memset(hw.apKey,0,sizeof(hw.apKey));
        memset(hw.apName,0,sizeof(hw.apName));
        airLab.linked=false;
    } else if (active >= Radio::Monitor) stopLab();
    if (active == Radio::Remote) stopHid();
    if (active == Radio::Blue || active == Radio::Nearby) {
        if (NimBLEDevice::isInitialized()) {
            if (active == Radio::Nearby) {
                auto* room = NimBLEDevice::getScan();
                if (room) room->stop();
            }
            auto* adv = NimBLEDevice::getAdvertising();
            if (adv) adv->stop();
            NimBLEDevice::deinit(true);
        }
    }
    if (nowUp) {
        esp_now_unregister_recv_cb();
        esp_now_deinit();
        nowUp = false;
        havePeer = false;
    }
    if (trail) {
        trail->stop();
        trail.reset();
    }
    if (active == Radio::Link || active == Radio::Trail) WiFi.mode(WIFI_OFF);
    active = Radio::Off;
    if (pending) xQueueReset(pending);
}

bool Board::setRadio(Radio mode, uint32_t token, uint8_t team) {
    radioStop();
    if (mode == Radio::Off) return true;
    if (!pending) pending = xQueueCreate(20, sizeof(AirEvent));
    if (!pending) return false;
    active = mode;
    bool ready = false;
    WiFi.persistent(false);
    if (mode==Radio::Portal) {
        lion.reset(new(std::nothrow) LionPortal());
        ready=lion && lion->begin(hw);
    } else if (mode >= Radio::Monitor) ready = startLab();
    else if (mode == Radio::Remote) ready = startHid();
    else if (mode == Radio::Link) {
        WiFi.setAutoReconnect(false);
        if (WiFi.mode(WIFI_STA) && esp_wifi_set_channel(pins::eventChannel, WIFI_SECOND_CHAN_NONE) == ESP_OK &&
            esp_now_init() == ESP_OK) {
            nowUp = true;
            ready = addPeer(everyone) && esp_now_register_recv_cb(onDatagram) == ESP_OK;
        }
    } else if (mode == Radio::Nearby || mode == Radio::Blue) ready = startBle(mode, token, team);
    else if (mode == Radio::Trail) ready = startTrail(hw, token);
    if (!ready) radioStop();
    return ready;
}

bool Board::send(const Packet& packet, const Peer* peer) {
    if (!nowUp || active != Radio::Link) return false;
    if (packet.kind == Kind::Card && !peer) return false;
    if (peer && (!havePeer || !(*peer == paired))) {
        if (havePeer) esp_now_del_peer(paired.addr);
        havePeer = false;
        if (!addPeer(peer->addr)) return false;
        havePeer = true;
        paired = *peer;
    }
    uint8_t encoded[wireBytes];
    encodePacket(packet, encoded);
    const uint8_t* address = peer ? peer->addr : everyone;
    return esp_now_send(address, encoded, sizeof(encoded)) == ESP_OK;
}

void Board::pollRadio(Badge& app) {
    if (active==Radio::Portal && lion) {
        lion->poll();
        airLab.linked=WiFi.softAPgetStationNum()!=0;
    } else if (active >= Radio::Monitor) pollLab(app);
    if (trail && active == Radio::Trail) trail->handleClient();
    if (!pending) return;
    for (int i = 0; i < 8; ++i) {
        AirEvent item;
        if (xQueueReceive(pending, &item, 0) != pdTRUE) break;
        if (item.type == AirEvent::Datagram && active == Radio::Link) {
            Packet p;
            if (decodePacket(item.data, sizeof(item.data), p)) app.receive(p, item.mac, millis());
        } else if (item.type == AirEvent::Count && active == Radio::Nearby) {
            const uint32_t token = item.data[1] | (uint32_t(item.data[2]) << 8) | (uint32_t(item.data[3]) << 16);
            if (token <= irMask) app.blue(token, item.data[4], item.signal, millis());
        } else if (item.type == AirEvent::Note && active == Radio::Blue) {
            app.note(reinterpret_cast<const char*>(item.data), millis());
        }
    }
}
}  // namespace sent
