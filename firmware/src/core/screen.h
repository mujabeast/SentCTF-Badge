#pragma once
#include <stdint.h>
#include <cstring>

namespace sent {
struct Screen {
    uint8_t data[1024]{};
    void clear() { memset(data, 0, sizeof(data)); }
    void dot(int x, int y, bool white = true);
    void box(int x, int y, int w, int h, bool white = true);
    void border(int x, int y, int w, int h, bool white = true);
    void line(int x0, int y0, int x1, int y1);
    void image(int x, int y, const uint8_t* bits, int w, int h);
    void text(int x, int y, const char* str, int scale = 1, bool white = true);
    void center(int y, const char* str, int scale = 1, bool white = true);
    void header(const char* str, const char* right = "");
    void footer(const char* str);
    void row(int rowIndex, const char* label, bool selected, const char* right = "");
    void progress(int x, int y, int w, int part, int whole);
    void qr(const char* value);
};
}  // namespace sent
