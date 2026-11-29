#pragma once

namespace mp {
// The Core2 is a little window into the world.
//  * Turning: yaw is rotation about true vertical (gravity), so pitching or rolling the unit never
//    cover render + LCD latency.
void initControls();
void setYaw(float yaw);          // previews / tests
void updateControls(float dt, float &outYaw, float &outSpeed, bool &trying);
float controlsYawRate();
float controlsPitchDeg();     // signed tilt from upright: + tipped forward, - tipped back
float controlsFlickDps();     // how fast the device is pitching right now (a flick)
}
