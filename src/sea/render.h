#pragma once
#include <stdint.h>
#include "../core/frame.h"

namespace sea {

// The frame: 160x120 palette indices shared by every world, scaled 2x to the panel (core/frame.h).
using core::FB_W;
using core::FB_H;
using core::frameBuffer;
using core::framePalette565;
using core::framePaletteRGB;
using core::frameBob;

// What the instruments show (written by the main loop each frame).
struct HudInfo {
    float throttle;             // 0..1
    float scanT;                // 0 idle, 0..1 reading, >1 done (fading)
    int scanX, scanY;           // panel pixels of the thing being read
    const char* banner;         // a place name arriving, or a message
    float bannerA;              // 0..1
    float hintA;                // the controls hint, fading out after the start
    bool showFps; int fps;
    bool muteIcon; bool muted; float muteA;
    bool cockpit;               // the cockpit view: depth, floor, knots, the compass and the throttle are on its dash
    bool mate; float mateBearing, mateDist, matePulse;   // the other pilot's sub (the ocean duo), for the compass
};
extern HudInfo g_hud;

void renderInit();
void renderFrame(float x, float y, float z, float yaw, float pitch, float timeSec);
// A world point on the panel (320x240 pixels). false if behind you / off screen. dist = metres.
bool renderProject(float wx, float wy, float wz, int& px, int& py, float& dist);
float renderFov();
void renderDitherOrigin(int& pan, int& hor);   // where the frame's ordered dither is anchored (it turns with the view)
bool renderProjectF(float wx, float wy, float wz, float& px, float& py);   // the same, unclamped (false: behind you)
bool renderDepthClear(int px, int py, float dist);   // panel pixel: nothing nearer than dist there (the ocean duo)
float renderFogAt(float dist, float& r, float& g, float& b);   // the water's haze at dist (0..1) and its colour (0..255)
const uint8_t* renderDepth();                         // the frame's depth codes (160x120; 255 open water), or null
uint8_t renderDepthCode(float dist);                  // dist's code: a pixel is clear when its code >= this
// The other pilot's sub (the ocean duo): its floodlights light the water and whatever they fall on. (Their hull and
// their bubbles are drawn on the overlay, sea/duo.inc; bub: x, y, z, age (s) per bubble, outside 0..MATE_BUB_LIFE: none.)
constexpr float MATE_BUB_LIFE = 2.6f;
struct MateView { bool on, lamp; float x, y, z, yaw, pitch; const float* bub; int nb; };
void renderSetMate(const MateView& m);


void renderRam();   // this world's big buffers onto the heap (before anything else; see core::worldAlloc)
}
