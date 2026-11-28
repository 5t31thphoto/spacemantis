#include "frame.h"
#include <string.h>
#include <math.h>
#include "mem.h"

namespace core {

uint8_t* fb = nullptr;
uint16_t pal565[256];
uint8_t palRGB[256 * 3];
int frameBobPx = 0;
uint8_t HW[17][17];
const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

static inline int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }

void frameInit() {
    if (!fb) fb = (uint8_t*)memFast(FB_W * FB_H);
    for (int r = 0; r <= 16; r++)
        for (int dy = 0; dy <= r; dy++) {
            float v = (r + 0.3f) * (r + 0.3f) - dy * dy;
            HW[r][dy] = v > 0.f ? (uint8_t)sqrtf(v) : 0;
        }
    memset(fb, 0, FB_W * FB_H);
    frameBobPx = 0;
}

void framePublish(const C3* P) {
    for (int i = 0; i < 256; i++) {
        int r = clampi((int)P[i].r, 0, 255), g = clampi((int)P[i].g, 0, 255), b = clampi((int)P[i].b, 0, 255);
        palRGB[i * 3] = r; palRGB[i * 3 + 1] = g; palRGB[i * 3 + 2] = b;
        uint16_t v = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
        pal565[i] = (uint16_t)((v >> 8) | (v << 8));
    }
}

}
