#include "board.h"
#include <Arduino.h>
#include <mbedtls/base64.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
#include <soc/gpio_reg.h>

namespace sent {
void Board::print(const char* text, Port port) {
    if (port == Port::Uart) Serial0.print(text);
    else Serial.print(text);
}

void Board::pumpBridge() {
    for (int i = 0; i < 96 && Serial.available() && Serial0.availableForWrite(); ++i) {
        const int c = Serial.read();
        if (c >= 0) Serial0.write(uint8_t(c));
    }
    for (int i = 0; i < 96 && Serial0.available() && Serial.availableForWrite(); ++i) {
        const int c = Serial0.read();
        if (c >= 0) Serial.write(uint8_t(c));
    }
}

void Board::bridge(bool start) {
    for (auto& line : lines) {
        line.used = 0;
        line.overflow = false;
    }
    const int pendingUart = Serial0.available();
    const int pendingUsb = Serial.available();
    for (int i = 0; i < pendingUart; ++i) Serial0.read();
    for (int i = 0; i < pendingUsb; ++i) Serial.read();
    bridgeOn = start;
}

void Board::pollSerial(Badge& app) {
    if (bridgeOn) {
        pumpBridge();
        return;
    }
    for (int source = 0; source < 2; ++source) {
        Stream& stream = source ? static_cast<Stream&>(Serial0) : static_cast<Stream&>(Serial);
        auto& line = lines[source];
        for (int n = 0; n < 96 && stream.available(); ++n) {
            const int c = stream.read();
            if (c == '\n' || c == '\r') {
                if (line.used && !line.overflow) {
                    line.buf[line.used] = 0;
                    app.line(line.buf, source ? Port::Uart : Port::Usb, millis());
                } else if (!source && line.overflow) print("ERR malformed line\n");
                mbedtls_platform_zeroize(line.buf, sizeof(line.buf));
                line.used = 0;
                line.overflow = false;
            } else if (c == 8 || c == 127) {
                if (line.used) --line.used;
            } else if (c >= 32 && c <= 126 && line.used + 1 < sizeof(line.buf)) {
                line.buf[line.used++] = char(c);
            } else line.overflow = true;
        }
    }
}

int Board::demoOtp(uint32_t epoch) {
    // RFC 6238 sample key only. No real account or enrolment storage.
    static const uint8_t demo[] = "12345678901234567890";
    uint8_t counter[8]{}, digest[20];
    uint64_t step = epoch / 30;
    for (int i = 7; i >= 0; --i) {
        counter[i] = uint8_t(step);
        step >>= 8;
    }
    const auto* md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA1);
    if (!md || mbedtls_md_hmac(md, demo, sizeof(demo) - 1, counter, sizeof(counter), digest)) return -1;
    const uint8_t* p = digest + (digest[19] & 15);
    uint32_t value = (uint32_t(p[0] & 127) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
    return int(value % 1000000);
}

bool Board::helper(const char* cmd, const char* arg) {
    const size_t len = strlen(arg);
    const auto* bytes = reinterpret_cast<const uint8_t*>(arg);
    if (!strcmp(cmd, "sha256")) {
        uint8_t digest[32];
        if (mbedtls_sha256_ret(bytes, len, digest, 0)) return false;
        for (auto byte : digest) Serial.printf("%02x", byte);
        Serial.println();
        return true;
    }
    bool encode = !strcmp(cmd, "b64");
    if (!encode && strcmp(cmd, "unb64")) return false;
    uint8_t buffer[448]{};
    size_t written = 0;
    int result = encode ? mbedtls_base64_encode(buffer, sizeof(buffer), &written, bytes, len)
                        : mbedtls_base64_decode(buffer, sizeof(buffer), &written, bytes, len);
    if (result != 0) return false;
    // Never forward terminal control sequences from decoded bytes.
    for (size_t i = 0; i < written; ++i) {
        if (buffer[i] < 32 || buffer[i] > 126) Serial.printf("\\x%02x", buffer[i]);
        else Serial.write(buffer[i]);
    }
    Serial.println();
    return true;
}

void Board::scope() {
    hw.scopeOk = false;
    if (!Serial) return;
    // Short timestamped logic snapshot. Never drive these shared bus pins here.
    struct Sample { uint32_t us; uint8_t bits; };
    static Sample samples[512];
    const uint32_t start = micros();
    for (int i = 0; i < countOf(samples); ++i) {
        const uint32_t deadline = start + uint32_t(i) * 20;
        while (!due(micros(), deadline)) delayMicroseconds(1);
        const uint32_t level = REG_READ(GPIO_IN_REG);
        samples[i].us = micros() - start;
        samples[i].bits = ((level >> pins::sda) & 1) | (((level >> pins::scl) & 1) << 1);
    }
    Serial.println("BEGIN VCD");
    Serial.println("$timescale 1 us $end\n$scope module qwiic $end\n$var wire 1 a SDA $end\n$var wire 1 b SCL $end\n$upscope $end\n$enddefinitions $end");
    int previous = -1;
    for (int i = 0; i < countOf(samples); ++i) {
        const auto& item = samples[i];
        if (item.bits == previous && i + 1 < countOf(samples)) continue;
        Serial.printf("#%lu\n%da\n%db\n", (unsigned long)item.us, item.bits & 1, (item.bits >> 1) & 1);
        previous = item.bits;
    }
    Serial.println("END VCD");
    hw.scopeOk = true;
}
}  // namespace sent
