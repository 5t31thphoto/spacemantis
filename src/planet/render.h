#pragma once
#include <stdint.h>
#include "../core/frame.h"

namespace mp {

// The frame: 160x120 palette indices shared by every world, scaled 2x to the panel (core/frame.h).
using core::FB_W;
using core::FB_H;
using core::frameBuffer;
using core::framePalette565;
using core::framePaletteRGB;
using core::frameBob;

void renderInit();
void renderFrame(float yaw, float distance, float speed, float timeSec);

// Draw the mute / sound-on icon over the finished frame (alpha 0..1 fades it out).
void renderMuteIcon(bool muted, float alpha);
void renderFps(int fps);
float renderFov();                        // radians across the screen
// The alignment drag: a diagnostic overlay (a green grid moving with the world away from a red grid left
void renderSetAlign(bool on, float dragSumRad);
void renderSetFlashlight(bool on);
// planet mods: the address of one base colour (see render.cpp); the number of time-of-day keys and each one's time
float* renderColourSlot(const char* group, int i, const char* field);
int renderSkyKeys();
void renderColoursReset();
void renderSetCritterScale(float k);   // an alien world's fauna: bigger or smaller
bool renderCritterAt(int i, int& px, int& py, int& tall);   // critter i on the panel (feet), false if out of view          // back to Earth's colours (before a world's recipe is applied)
float renderSkyKeyTime(int i);       // long-press B: a warm hand-light for dark nights and storms
bool renderFlashlight();                 // a tiny frame-rate readout in the corner


void renderRam();   // this world's big buffers onto the heap (before anything else; see core::worldAlloc)
}
