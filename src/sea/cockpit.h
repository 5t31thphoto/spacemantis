#pragma once
// ============================================================
//  The sub's cockpit view (switchable: hold B, as in the other games; a double tap is the floodlights now). The canopy (the user's art,
//  cockpit_art.h) lies on the overlay with its glass clear; its live instruments are drawn into the slots
//  the art left for them: the sonar, depth and floor, knots and throttle, the lights, the scanner, the
//  heading, and nine dials. The classic HUD's readouts move onto the dash (render.cpp skips them).
//  The overlay holds the canopy from frame to frame: each frame only what changed is put back (the slots,
//  and whatever effects touched: cockpitMark), and a card that used the overlay makes it repaint whole.
// ============================================================
#include <stdint.h>

namespace sea {

bool cockpitOn();
void cockpitSet(bool on);          // remembered (core/settings: "sub")
void cockpitLoad();                // the remembered view, at the start of a dive
void cockpitInvalidate();          // something else drew over the overlay: the next frame repaints it whole
// The overlay, frame to frame, in either view. After the world's frame: put back what the last frame's effects
// touched (the canopy in the cockpit view, nothing in the classic one), then the cockpit's instruments.
// x, y: the sub (world metres) for the sonar.
void cockpitFrame(float x, float y, float dt);
void cockpitMark(int x0, int y0, int x1, int y1);   // effects drawn on the overlay this frame (put back next frame)
void cockpitShow();                // ...and the overlay on: every row (the canopy), or just the rows drawn on
void cockpitMate(bool on, float x, float y);        // the other pilot's sub, for the sonar (the ocean duo)

}  // namespace sea
