#pragma once
// The indexed frame every dreamt world draws into (the planet's surface, the sea, the transitions between them):
// 160x120 palette indices, doubled to the 320x240 panel by display.cpp. The 256-entry palette is rebuilt every
// frame by whichever world is on screen and published here.
#include <stdint.h>

namespace core {

constexpr int FB_W = 160;
constexpr int FB_H = 120;

extern uint8_t* fb;                    // FB_W * FB_H palette indices (internal RAM, made by frameInit)
extern uint16_t pal565[256];           // byte-swapped RGB565 (panel order)
extern uint8_t palRGB[256 * 3];        // RGB888 (host previews, screenshots)
extern int frameBobPx;                 // vertical bob in panel pixels (the planet's walk)
extern uint8_t HW[17][17];             // half-width of a pixel disc of radius r at row dy (splats)
extern const uint8_t BAYER[16];        // 4x4 ordered dither

struct C3 { float r, g, b; };
void frameInit();                      // the splat table, a cleared frame
void framePublish(const C3* P);        // clamp a built palette to 8 bits and publish it (RGB888 and panel RGB565)

inline const uint8_t*  frameBuffer()     { return fb; }
inline const uint16_t* framePalette565() { return pal565; }
inline const uint8_t*  framePaletteRGB() { return palRGB; }
inline int             frameBob()        { return frameBobPx; }

}
