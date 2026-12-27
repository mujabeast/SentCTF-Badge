#include "board.h"
#include "core/pulses.h"
#include <Arduino.h>
#include <driver/rmt.h>
#include <freertos/ringbuf.h>

namespace sent {
namespace {
constexpr auto tx = RMT_CHANNEL_0, led = RMT_CHANNEL_1, rx = RMT_CHANNEL_4;
// ESP32-S3 provides 48 symbols per block. LED output occupies TX blocks 1 and 2.
RingbufHandle_t receiveBuffer = nullptr;
rmt_item32_t txItems[(Capture::limit+1)/2]{};
uint32_t sentWord = 0, sentAt = 0;
bool started = false;
}

void Board::initTiming() {
    pinMode(pins::irOut, OUTPUT);
    digitalWrite(pins::irOut, LOW);
    rmt_config_t sendConfig = RMT_DEFAULT_CONFIG_TX(gpio_num_t(pins::irOut), tx);
    sendConfig.tx_config.carrier_en = true;
    sendConfig.tx_config.carrier_freq_hz = 38000;
    sendConfig.tx_config.carrier_duty_percent = 33;
    hw.irTx = rmt_config(&sendConfig) == ESP_OK && rmt_driver_install(tx, 0, 0) == ESP_OK;
    rmt_config_t readConfig = RMT_DEFAULT_CONFIG_RX(gpio_num_t(pins::irIn), rx);
    readConfig.mem_block_num = 4;
    readConfig.rx_config.idle_threshold = 12000;
    readConfig.rx_config.filter_ticks_thresh = 150;
    hw.irRx = rmt_config(&readConfig) == ESP_OK && rmt_driver_install(rx, 4096, 0) == ESP_OK &&
              rmt_get_ringbuf_handle(rx, &receiveBuffer) == ESP_OK && receiveBuffer && rmt_rx_start(rx, true) == ESP_OK;
    rmt_config_t rgbConfig = RMT_DEFAULT_CONFIG_TX(gpio_num_t(pins::pixels), led);
    rgbConfig.clk_div = 2;  // 25 ns per tick
    rgbConfig.mem_block_num = 2;
    hw.pixels = rmt_config(&rgbConfig) == ESP_OK && rmt_driver_install(led, 0, 0) == ESP_OK;
    const uint32_t off[3]{};
    lights(off);
}

bool Board::beam(uint32_t word) {
    if (!hw.irTx || (started && millis() - sentAt < 108)) return false;
    if (started && rmt_wait_tx_done(tx, 0) != ESP_OK) return false;
    if (rmt_set_tx_carrier(tx,true,702,1403,RMT_CARRIER_LEVEL_HIGH)!=ESP_OK) return false;
    Burst pulses[burstCount];
    makePulseTrain(word, pulses);
    for (int i = 0; i < burstCount; ++i) {
        txItems[i].level0 = 1;
        txItems[i].duration0 = pulses[i].mark;
        txItems[i].level1 = 0;
        txItems[i].duration1 = pulses[i].space;
    }
    if (rmt_write_items(tx, txItems, burstCount, false) != ESP_OK) return false;
    started = true;
    sentWord = word;
    sentAt = millis();
    return true;
}

bool Board::emitIR(const uint16_t* durations,int n,int hz) {
    if (!hw.irTx || n<9 || n>Capture::limit || !(n&1) || (started &&
        (millis()-sentAt<160 || rmt_wait_tx_done(tx,0)!=ESP_OK))) return false;
    const int period=80000000/hz;
    if (rmt_set_tx_carrier(tx,true,period/3,period-period/3,RMT_CARRIER_LEVEL_HIGH)!=ESP_OK) return false;
    for (int i=0;i<n;i+=2) {
        auto& sym=txItems[i/2];
        sym.level0=1;
        sym.duration0=durations[i];
        sym.level1=0;
        sym.duration1=i+1<n?durations[i+1]:1000;
    }
    if (rmt_write_items(tx,txItems,(n+1)/2,false)!=ESP_OK) return false;
    started=true;
    sentAt=millis();
    return true;
}

void Board::pollLight(Badge& app) {
    if (!hw.irRx) return;
    for (int j = 0; j < 3; ++j) {
        size_t bytes = 0;
        auto* frames = static_cast<rmt_item32_t*>(xRingbufferReceive(receiveBuffer, &bytes, 0));
        if (!frames) return;
        if (app.current()==Extras && app.toolsLab().listening()) {
            uint16_t durations[Capture::limit]{};
            int n=0;
            for (size_t i=0;i<bytes/sizeof(*frames) && n<=Capture::limit;++i) {
                auto f=frames[i];
                for (int half=0;half<2;++half) {
                    int duration=half?f.duration1:f.duration0;
                    bool space=half?f.level1:f.level0;
                    if (!duration || (!n && space)) continue;
                    if (n>=Capture::limit || space!=bool(n&1)) { n=Capture::limit+1; break; }
                    durations[n++]=duration;
                }
            }
            vRingbufferReturnItem(receiveBuffer,frames);
            if (n<=Capture::limit && !(n&1)) --n;
            app.toolsLab().capture(durations,n,millis());
            continue;
        }
        Burst pulses[35]{};
        int marks = 0;
        for (size_t i = 0; i < bytes / sizeof(*frames) && marks < 35; ++i) {
            const rmt_item32_t f = frames[i];
            for (int half = 0; half < 2; ++half) {
                const uint16_t duration = half ? f.duration1 : f.duration0;
                const bool level = half ? f.level1 : f.level0;
                if (!duration) break;
                if (!level && marks < 35) pulses[marks++].mark = duration;
                if (level && marks) pulses[marks - 1].space = duration;
            }
        }
        vRingbufferReturnItem(receiveBuffer, frames);
        uint32_t word;
        if (!parsePulseTrain(pulses, marks, word)) continue;
        // Reject our reflection during games. The factory screen explicitly permits a loopback.
        if (started && word == sentWord && millis() - sentAt < 175 && !app.isTesting()) continue;
        app.optical(word, millis());
    }
}

void Board::lights(const uint32_t* rgb) {
    if (!hw.pixels || !memcmp(lastPixels, rgb, sizeof(lastPixels))) return;
    rmt_item32_t sequence[73]{};
    int index = 0;
    for (int i = 0; i < 3; ++i) {
        const uint32_t grb = ((rgb[i] & 0xff00) << 8) | ((rgb[i] & 0xff0000) >> 8) | (rgb[i] & 255);
        for (int bit = 23; bit >= 0; --bit) {
            auto& symbol = sequence[index++];
            bool one = grb & (1u << bit);
            symbol.level0 = 1;
            symbol.level1 = 0;
            symbol.duration0 = one ? 32 : 14;
            symbol.duration1 = one ? 18 : 36;
        }
    }
    sequence[72].duration0 = 12800;  // 320 us reset low
    sequence[72].duration1 = 1;
    if (rmt_write_items(led, sequence, 73, true) == ESP_OK) memcpy(lastPixels, rgb, sizeof(lastPixels));
}
}  // namespace sent
