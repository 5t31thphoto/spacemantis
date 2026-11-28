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
};
extern HudInfo g_hud;

void renderInit();
void renderFrame(float x, float y, float z, float yaw, float pitch, float timeSec);
// A world point on the panel (320x240 pixels). false if behind you / off screen. dist = metres.
bool renderProject(float wx, float wy, float wz, int& px, int& py, float& dist);
float renderFov();


void renderRam();   // this world's big buffers onto the heap (before anything else; see core::worldAlloc)
}
