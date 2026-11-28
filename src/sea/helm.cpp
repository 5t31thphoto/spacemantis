// Size over speed here: this code runs per object or per frame, not per pixel or per sample, and the app shares
// flash with others (see README, "Footprint").
#pragma GCC optimize("Os")
#include <stdlib.h>
#include "helm.h"
#include "haptics.h"
#include "../core/input.h"
#include <M5Unified.h>
#include <math.h>

namespace sea {

// ======================= TUNING: how she handles =======================
// Tilt is read as an angle from the pose you held at the start (or when you last pressed B), so it works the
// same whether you hold the Core2 upright, reclined or flat.
// Stick: past the deadzone, the tilt ramps to full stick at FULL_DEG (expo in between).
constexpr float PITCH_DEADZONE_DEG = 3.f;     // tip (or lean) less than this: nothing (a resting hand holds course)
constexpr float PITCH_FULL_DEG     = 22.f;    // tip (or lean) this far past the deadzone: full dive / climb / turn
constexpr float STICK_EXPO         = 0.55f;   // 0 = linear, 1 = all expo (gentle near centre, sharp at the edge)
constexpr bool  INVERT_PITCH       = false;   // true: tip the top away to climb (a flight-sim "pull back")
constexpr bool  INVERT_YAW         = false;
// Response: tilt sets how fast she turns. Bigger rates = quicker; bigger mass = heavier, slower to start and stop.
constexpr float TURN_RATE      = 1.10f;       // rad/s of yaw at full stick
constexpr float PITCH_RATE     = 0.95f;       // rad/s of pitch at full stick
constexpr float ATTITUDE_MASS  = 0.24f;       // seconds to answer the stick (the heavy feel)
constexpr float STICK_SMOOTH   = 0.08f;       // seconds of smoothing on the raw tilt
constexpr float MAX_PITCH      = 1.35f;       // rad (about 77 degrees) nose up or down: steep enough for a drop-off
constexpr float LEVEL_TIME     = 0.35f;       // seconds for B to bring the nose level
// Slide on the screen: radians per panel pixel of finger travel.
constexpr float SLIDE_YAW      = 0.0095f;
constexpr float SLIDE_PITCH    = 0.011f;
// Touch timings.
constexpr uint32_t LONG_PRESS_MS = 1000;      // hold still this long for sound on/off
constexpr uint32_t TAP_MS        = 450;       // shorter than this (and still) is a tap: scan
// Also: speed is CRUISE_MS / FLANK_MS in helm.h, how quickly she reaches it is SPEED_TAU in main.cpp, and how
// far the view tilts with the nose is VIEW_PITCH_MAX in render.cpp.
// =======================================================================

static float s_yaw = 0.f, s_pitch = 0.f, s_throttle = 0.5f;
static float s_rateYaw = 0.f, s_ratePitch = 0.f;
static float s_tiltX = 0.f, s_tiltY = 0.f;
static core::Stick s_stick;                 // the shared tilt stick and touch pad (core/input.h)
static core::Pad s_pad;
static const core::StickCfg STICK = {PITCH_DEADZONE_DEG, PITCH_FULL_DEG, STICK_EXPO, STICK_SMOOTH, 1.25f};
static const core::PadCfg PAD = {TAP_MS, LONG_PRESS_MS, 7};
static float s_levelT = 0.f;
static bool s_dragging = false;

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

void helmInit(float yaw) {
    s_yaw = yaw; s_pitch = -0.08f; s_throttle = 0.5f;
    s_rateYaw = s_ratePitch = 0.f; s_tiltX = s_tiltY = 0.f;
    s_stick.reset(); s_levelT = 0.f;
    s_pad.reset(); s_dragging = false;
}

float helmYaw() { return s_yaw; }
float helmPitch() { return s_pitch; }
float helmThrottle() { return s_throttle; }
float helmTurnRate() { return s_rateYaw; }
float helmPitchRate() { return s_ratePitch; }
bool helmDragging() { return s_dragging; }
void helmSetThrottle(float t) { s_throttle = clampf(t, 0.f, 1.f); }
void helmSetAttitude(float yaw, float pitch) { s_yaw = yaw; s_pitch = pitch; s_rateYaw = s_ratePitch = 0.f; }
void helmNudge(float dyaw, float dpitch) { s_yaw += dyaw; s_pitch = clampf(s_pitch + dpitch, -1.2f, 1.2f); }

// 0 .. 0.5 ramps stop .. cruise, 0.5 .. 1 ramps cruise .. flank
float helmSpeedWanted() {
    return s_throttle <= 0.5f ? CRUISE_MS * (s_throttle / 0.5f) : CRUISE_MS + (FLANK_MS - CRUISE_MS) * (s_throttle - 0.5f) * 2.f;
}


void helmLevel() {
    s_stick.capture();
    s_tiltX = s_tiltY = 0.f; s_rateYaw = s_ratePitch = 0.f;
    s_levelT = 1.2f;
}


void helmUpdate(float dt, bool flying, HelmEvents& ev) {
    M5.update();
    ev = HelmEvents();
    // ---------------- touch: the shared pad (slider, slide to steer, tap to scan, long press to mute) ----------------
    core::PadOut po;
    s_pad.update(PAD, flying, s_throttle, po);
    s_dragging = po.dragging;
    if (po.dx || po.dy) {
        // slide = steer directly: yaw and pitch, the world moves with your finger
        s_yaw += po.dx * SLIDE_YAW;
        s_pitch = clampf(s_pitch + po.dy * SLIDE_PITCH, -MAX_PITCH, MAX_PITCH);
        s_levelT = 0.f;
    }
    ev.longPress = po.longPress;
    if (po.tap) { ev.tap = true; ev.tapX = po.tapX; ev.tapY = po.tapY; }

    // ---------------- buttons (quick taps act on release, so a hold never also does the tap) ----------------
    ev.aHold = M5.BtnA.wasHold(); ev.aClick = M5.BtnA.wasClicked();
    ev.bHold = M5.BtnB.wasHold(); ev.bClick = M5.BtnB.wasClicked();
    ev.cHold = M5.BtnC.wasHold(); ev.cClick = M5.BtnC.wasClicked();
    ev.anyButton = M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || M5.BtnC.wasPressed();

    // ---------------- tilt: the shared stick (yaw and pitch use the same tuning) ----------------
    s_stick.update(dt, STICK, 8);
    s_tiltY = s_stick.tip * (INVERT_PITCH ? -1.f : 1.f);     // + = top away = dive
    s_tiltX = s_stick.lean * (INVERT_YAW ? -1.f : 1.f);
    if (!flying) { s_rateYaw = s_ratePitch = 0.f; return; }
    // attitude: tilt sets the rates, with a submarine's mass
    float k = 1.f - expf(-dt / ATTITUDE_MASS);
    s_rateYaw += (-s_tiltX * TURN_RATE - s_rateYaw) * k;              // lean right: turn right (SpaceMantis's sense)
    s_ratePitch += (-s_tiltY * PITCH_RATE - s_ratePitch) * k;          // tip the top away: nose down (pitch is nose-up +)
    s_yaw += s_rateYaw * dt;
    s_pitch += s_ratePitch * dt;
    if (s_levelT > 0.f) {                                         // B: the trim brings her level
        s_levelT -= dt;
        s_pitch += (0.f - s_pitch) * (1.f - expf(-dt / LEVEL_TIME));
    }
    s_pitch = clampf(s_pitch, -MAX_PITCH, MAX_PITCH);
    if (s_yaw > 1000.f || s_yaw < -1000.f) s_yaw = fmodf(s_yaw, 6.28318531f);
}

}
