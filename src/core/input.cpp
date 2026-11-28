#include "input.h"
#include "haptics.h"
#include <M5Unified.h>
#include <math.h>
#include <stdlib.h>

namespace core {

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

// The device's attitude from gravity: pitch is the tip about its horizontal axis (top away = +), roll the lean.
// atan2 keeps both meaningful at any holding angle (raw accel.y is symmetric near upright: tipping either way
// lowers it, which once read tipping back as another dive).
static void attitudeFrom(float ax, float ay, float az, float& pitch, float& roll) {
    pitch = atan2f(az, ay);
    roll = atan2f(ax, sqrtf(ay * ay + az * az));
}

void Stick::capture() {
    if (M5.Imu.update()) {
        auto d = M5.Imu.getImuData();
        attitudeFrom(d.accel.x, d.accel.y, d.accel.z, neutralPitch, neutralRoll);
        valid = true;
    }
}

void Stick::update(float dt, const StickCfg& c, int settleFrames) {
    if (!valid) {                                    // let the IMU settle, then take the pose you hold
        if (++settle > settleFrames) capture();
        return;
    }
    if (!M5.Imu.update()) return;
    auto d = M5.Imu.getImuData();
    gyroZ = d.gyro.z;
    float p, r;
    attitudeFrom(d.accel.x, d.accel.y, d.accel.z, p, r);
    float dp = p - neutralPitch, dr = r - neutralRoll;
    if (dp > 3.14159265f) dp -= 6.2831853f; else if (dp < -3.14159265f) dp += 6.2831853f;
    auto shape = [&](float rad) {                     // degrees -> stick: a deadzone, then expo up to full
        float a = fabsf(rad) * 57.29578f;
        if (a < c.deadDeg) return 0.f;
        float u = clampf((a - c.deadDeg) / c.fullDeg, 0.f, c.overdrive);
        return (rad < 0.f ? -1.f : 1.f) * (u * (1.f - c.expo) + u * u * c.expo);
    };
    float k0 = 1.f - expf(-dt / c.smoothSec);
    tip += (shape(dp) - tip) * k0;
    lean += (shape(dr) - lean) * k0;
}

void throttleFromY(int y, float& throttle) {
    float t = 1.f - (float)(y - SLIDER_Y0) / (SLIDER_Y1 - SLIDER_Y0);
    t = clampf(t, 0.f, 1.f);
    if (fabsf(t - 0.5f) < 0.04f) t = 0.5f;                       // a soft detent at cruise
    if ((throttle < 0.5f) != (t < 0.5f) || (throttle == 0.5f) != (t == 0.5f)) hx::pop(0.15f, 0.01f);
    throttle = t;
}

void Pad::update(const PadCfg& c, bool flying, float& throttle, PadOut& out) {
    out = PadOut();
    auto td = M5.Touch.getDetail();
    uint32_t now = millis();
    if (td.wasPressed()) {
        down = true; dragging = false; sliding = false; longFired = false;
        x0 = lx = td.x; y0 = ly = td.y; t0 = now;
        if (flying && td.x >= SLIDER_X - 6 && td.y >= SLIDER_Y0 - 12 && td.y <= SLIDER_Y1 + 12) { sliding = true; throttleFromY(td.y, throttle); }
    }
    if (down && td.isPressed()) {
        int dx = td.x - lx, dy = td.y - ly;
        if (sliding) throttleFromY(td.y, throttle);
        else {
            if (!dragging && (abs(td.x - x0) + abs(td.y - y0)) > c.dragPx && flying && !longFired) dragging = true;
            if (dragging && flying) { out.dx = dx; out.dy = dy; }
            if (c.longMs && !dragging && !longFired && td.y < 240 && now - t0 > c.longMs) { longFired = true; out.longPress = true; }
        }
        lx = td.x; ly = td.y;
    }
    if (td.wasReleased()) {
        if (down && !dragging && !sliding && !longFired && now - t0 < c.tapMs) { out.tap = true; out.tapX = x0; out.tapY = y0; }
        down = false; dragging = false; sliding = false;
    }
    out.dragging = dragging;
    out.sliding = sliding;
}

}
