#pragma once
// The flight controls the ship and the sub share (the planet walks with its own window controls, planet/sim.*):
//  * Stick: tilt read as an angle from a neutral pose captured when you start (or re-centre), so it works the same
//    held upright, reclined or flat. A deadzone, then expo up to full stick.
//  * Pad: one finger on the glass. The throttle slider on the right edge (a soft detent at the middle), a slide
//    anywhere else to steer directly, a quick still touch is a tap, a long still touch a long press.
#include <stdint.h>

namespace core {

constexpr int SLIDER_X = 320 - 22, SLIDER_Y0 = 44, SLIDER_Y1 = 196;   // panel pixels

struct StickCfg { float deadDeg, fullDeg, expo, smoothSec, overdrive; };   // overdrive: how far past full stick a hard tilt reaches (1.25 = 25%)
struct Stick {
    float neutralPitch = 0.f, neutralRoll = 0.f;   // radians
    bool valid = false;
    int settle = 0;
    float tip = 0.f;            // -1..1(+): the top tipped away from the neutral pose (+)
    float lean = 0.f;           // -1..1(+): leaned right (+)
    float gyroZ = 0.f;          // the last gyro reading about the screen's normal (deg/s): a steering-wheel twist
    void reset() { valid = false; settle = 0; tip = lean = 0.f; }
    void capture();                                 // take the pose held now as neutral
    void update(float dt, const StickCfg& c, int settleFrames = 0);   // reads the IMU (first, let it settle)
};

struct PadCfg { uint32_t tapMs; uint32_t longMs; int dragPx; };   // longMs 0: no long press
struct PadOut {
    bool tap; int tapX, tapY;   // a quick still touch, released
    bool longPress;             // a long still touch (fires once, while held)
    bool dragging; int dx, dy;  // a slide: this frame's movement
    bool sliding;               // on the throttle slider
};
struct Pad {
    bool down = false, dragging = false, sliding = false, longFired = false;
    int x0 = 0, y0 = 0, lx = 0, ly = 0;
    uint32_t t0 = 0;
    void reset() { down = dragging = sliding = longFired = false; }
    // flying: steering and the slider are live (false while a card or a screen is up: only taps).
    void update(const PadCfg& c, bool flying, float& throttle, PadOut& out);
};
// The slider: 0 at the bottom, 1 at the top, a soft detent at 0.5 (a click in the hands when you cross it).
void throttleFromY(int y, float& throttle);

}
