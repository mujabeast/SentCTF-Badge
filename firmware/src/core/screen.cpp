#include "screen.h"
#include <algorithm>
#include <cstdlib>
#include <qrcodegen.h>

namespace sent {
// Printable ASCII. Each column is stored top bit first from the LSB.
static constexpr uint8_t font[][5] = {
    {0,0,0,0,0}, {0,0,95,0,0}, {0,7,0,7,0}, {20,127,20,127,20},
    {36,42,127,42,18}, {35,19,8,100,98}, {54,73,85,34,80}, {0,5,3,0,0},
    {0,28,34,65,0}, {0,65,34,28,0}, {20,8,62,8,20}, {8,8,62,8,8},
    {0,80,48,0,0}, {8,8,8,8,8}, {0,96,96,0,0}, {32,16,8,4,2},
    {62,81,73,69,62}, {0,66,127,64,0}, {98,81,73,73,70}, {34,65,73,73,54},
    {24,20,18,127,16}, {39,69,69,69,57}, {62,73,73,73,50}, {1,113,9,5,3},
    {54,73,73,73,54}, {38,73,73,73,62}, {0,54,54,0,0}, {0,86,54,0,0},
    {8,20,34,65,0}, {20,20,20,20,20}, {0,65,34,20,8}, {2,1,81,9,6},
    {62,65,93,85,30}, {126,9,9,9,126}, {127,73,73,73,54}, {62,65,65,65,34},
    {127,65,65,34,28}, {127,73,73,73,65}, {127,9,9,9,1}, {62,65,73,73,122},
    {127,8,8,8,127}, {0,65,127,65,0}, {32,64,65,63,1}, {127,8,20,34,65},
    {127,64,64,64,64}, {127,2,12,2,127}, {127,4,8,16,127}, {62,65,65,65,62},
    {127,9,9,9,6}, {62,65,81,33,94}, {127,9,25,41,70}, {38,73,73,73,50},
    {1,1,127,1,1}, {63,64,64,64,63}, {31,32,64,32,31}, {63,64,56,64,63},
    {99,20,8,20,99}, {7,8,112,8,7}, {97,81,73,69,67}, {0,127,65,65,0},
    {2,4,8,16,32}, {0,65,65,127,0}, {4,2,1,2,4}, {64,64,64,64,64},
    {0,1,2,0,0}, {32,84,84,84,120}, {127,72,68,68,56}, {56,68,68,68,32},
    {56,68,68,72,127}, {56,84,84,84,24}, {8,126,9,1,2}, {12,82,82,82,62},
    {127,8,4,4,120}, {0,68,125,64,0}, {32,64,68,61,0}, {127,16,40,68,0},
    {0,65,127,64,0}, {124,4,24,4,120}, {124,8,4,4,120}, {56,68,68,68,56},
    {124,20,20,20,8}, {8,20,20,24,124}, {124,8,4,4,8}, {72,84,84,84,32},
    {4,63,68,64,32}, {60,64,64,32,124}, {28,32,64,32,28}, {60,64,48,64,60},
    {68,40,16,40,68}, {12,80,80,80,60}, {68,100,84,76,68}, {0,8,54,65,0},
    {0,0,127,0,0}, {0,65,54,8,0}, {8,4,8,16,8}
};
static_assert(sizeof(font) / sizeof(*font) == 95, "ASCII table");

void Screen::dot(int x, int y, bool white) {
    if (unsigned(x) >= 128 || unsigned(y) >= 64) return;
    uint8_t& v = data[(y >> 3) * 128 + x];
    if (white) v |= uint8_t(1 << (y & 7));
    else v &= uint8_t(~(1 << (y & 7)));
}

void Screen::box(int x, int y, int w, int h, bool white) {
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c) dot(x + c, y + r, white);
}

void Screen::border(int x, int y, int w, int h, bool white) {
    box(x, y, w, 1, white);
    box(x, y + h - 1, w, 1, white);
    box(x, y, 1, h, white);
    box(x + w - 1, y, 1, h, white);
}

void Screen::line(int x0, int y0, int x1, int y1) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        dot(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int twice = 2 * err;
        if (twice >= dy) { err += dy; x0 += sx; }
        if (twice <= dx) { err += dx; y0 += sy; }
    }
}

void Screen::image(int x, int y, const uint8_t* bits, int w, int h) {
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            if (bits[j * ((w + 7) / 8) + i / 8] & (1 << (i & 7))) dot(x + i, y + j);
        }
    }
}

void Screen::text(int x, int y, const char* s, int scale, bool white) {
    if (!s) return;
    for (; *s && x < 128; ++s, x += scale * 6) {
        int idx = *s >= 32 && *s <= 126 ? *s - 32 : '?' - 32;
        for (int i = 0; i < 5; ++i) {
            for (int j = 0; j < 7; ++j) {
                if (font[idx][i] & (1 << j)) box(x + i * scale, y + j * scale, scale, scale, white);
            }
        }
    }
}

void Screen::center(int y, const char* str, int scale, bool white) {
    text(std::max(0, (128 - (int(strlen(str)) * 6 - 1) * scale) / 2), y, str, scale, white);
}

void Screen::header(const char* str, const char* right) {
    box(0, 0, 128, 11);
    text(3, 2, str, 1, false);
    text(126 - 6 * int(strlen(right)), 2, right, 1, false);
}

void Screen::footer(const char* str) {
    for (int x = 0; x < 128; x += 3) dot(x, 53);
    center(56, str);
}

void Screen::row(int r, const char* label, bool selected, const char* right) {
    const int y = 12 + r * 10;
    if (selected) box(0, y, 128, 10);
    text(2, y + 1, selected ? ">" : " ", 1, !selected);
    text(10, y + 1, label, 1, !selected);
    text(126 - int(strlen(right)) * 6, y + 1, right, 1, !selected);
}

void Screen::progress(int x, int y, int w, int part, int whole) {
    border(x, y, w, 6);
    if (whole > 0) box(x + 2, y + 2, std::clamp(part, 0, whole) * (w - 4) / whole, 2);
}

void Screen::qr(const char* value) {
    uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(4)];
    uint8_t work[sizeof(code)];
    if (!qrcodegen_encodeText(value, work, code, qrcodegen_Ecc_LOW, 1, 4, qrcodegen_Mask_AUTO, true)) {
        center(28, "Use a shorter link");
        return;
    }
    const int n = qrcodegen_getSize(code);
    const int scale = 64 / (n + 8);
    const int start = (64 - scale * n) / 2;
    box(0, 0, 64, 64);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            if (qrcodegen_getModule(code, x, y)) box(start + x * scale, start + y * scale, scale, scale, false);
        }
    }
}
}  // namespace sent
