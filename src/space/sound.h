#pragma once
// Space's sound on the shared engine (core/audio.h): the hum of the drive, the hush of each layer of subspace,
// every verb's voice, and the score conducted by how long and steadily you fly.
#include <stdint.h>

namespace sm {

enum SpaceSfx : uint8_t {
  SSFX_TAP, SSFX_DETENT, SSFX_FIRE, SSFX_HIT, SSFX_BOOM, SSFX_BEAM, SSFX_HAIL, SSFX_DOCK, SSFX_UNDOCK,
  SSFX_GATE, SSFX_PORTAL, SSFX_SCOOP, SSFX_PROBE, SSFX_BEAMDOWN, SSFX_SUBDROP, SSFX_BEAMUP, SSFX_SELL, SSFX_ALARM,
  SSFX_JOURNAL
};

// What the ship is doing, written by the main loop each frame (read by the sound core).
struct SpaceCue {
  float t;            // seconds flying since the start / since coming back up
  float speed;        // 0..1 of boost
  float throttle;     // 0..1
  float steady;       // seconds of steady flight (no turns, no fights)
  uint8_t layer;      // 0 real space .. 4 the deep cove
  float hue;          // the layer's colour (degrees): tints the drone
  float danger;       // 0..1 combat, hull stress
  float body;         // 0..1 near a heavy body (giant, star, world)
  float portal;       // 0..1 a portal close
  float beam;         // 0..1 a beam working (mine, scoop, scan, transporter)
  bool docked;        // the station board is up
  float awe;          // 0..1 a moment
};
extern SpaceCue g_spaceCue;

void spaceSoundBegin();          // start (or switch the engine to) space's sound
void spaceSfx(uint8_t kind, float arg = 0.f);

}
