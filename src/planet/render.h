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
bool renderFlashlight();
// The flashlight, cast into the world (see render.cpp): on the overlay, after the frame; the light at a frame column for
// something z metres ahead standing h metres up (the other pilot's card uses it too), and a colour lit by it.
bool renderTorchOn();
void renderTorch(uint16_t* o, int& x0, int& y0, int& x1, int& y1);
float renderTorchAt(float fx, float z, float h);
uint16_t renderTorchColor(int r, int g, int b, float I);         // my flashlight's light at a frame pixel (0 off .. ~1.3 the middle of its pool)                 // a tiny frame-rate readout in the corner


void renderRam();
// the surface duo: the other pilot, in the field plane relative to you; after the frame, where they fell on it
struct PartnerShot { int x0, y0, w, h, feetX, feetY; float tall; const uint8_t* mask; int stride; };
void renderSetPartner(bool on, float x, float y);
bool renderPartnerShot(PartnerShot& s);
void renderCardTint(float rgb[3]);
void renderCompass(float yaw, bool friendOn, float friendBearing, float friendDist, float pulse);   // this world's big buffers onto the heap (before anything else; see core::worldAlloc)
}
