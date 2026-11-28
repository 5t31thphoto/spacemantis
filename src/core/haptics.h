#pragma once
// The motor: one engine for every world. The Core2's speaker can't move air below ~200 Hz, so the low end of
// everything is felt instead: an ERM motor following setVibration(0..255). Four kinds of source are mixed as a
// soft sum (layers stack without clipping), remapped above the motor's dead zone, and the I2C register is only
// written when the level really changes.
//   * layers: continuous hums with a pulse and some grit. hum() lives for the frame it's called in (call it every
//     frame you want it); hold() keeps a level until it's changed.
//   * one-shots: pop, thud, boom, swell, stutter, heartbeat.
//   * gestures: keyframed level curves (a footstep on gravel, a deer's hooves), optionally delayed.
//   * taps: a flat level for a few milliseconds.
// Each world adds its own vocabulary on top (planet/haptics.h, sea/haptics.h); space uses these directly.
#include <stdint.h>

namespace hx {

enum Hum : uint8_t {
  HUM_BODY = 0,   // tidal throb near massive bodies
  HUM_PORTAL,     // spacetime tearing: builds as a portal approaches
  HUM_DEEP,       // the ambient pressure of subspace
  HUM_BEAM,       // mining / scoop / tractor / transporter texture
  HUM_ENGINE,     // engine purr (the ship's drive, the sub's screw)
  HUM_TURB,       // turbulence (its own layer: never muddies the others)
  HUM_RUMBLE,     // weather and ground: a storm's wind, vents
  HUM_LINE,       // a fishing line under tension
  HUM_COUNT
};

struct Key { uint8_t level; uint16_t ms; };
#define HX_G(arr) arr, (int)(sizeof(arr) / sizeof(arr[0]))

void begin();
void update(float dt);                                         // drives the motor
float level();                                                 // current output 0..1 (for visuals)

// layers
void hum(Hum ch, float level, float pulseHz = 0.f, float grit = 0.f);    // this frame only
void hold(Hum ch, float level, float pulseHz = 0.f, float grit = 0.f);   // until changed
// one-shots
void pop(float strength, float decaySec = 0.035f);            // weapon fire, clicks, detents
void thud(float strength);                                     // incoming hit, collision
void swell(float peak, float riseSec, float fallSec);          // thread, dock, arrival
void stutter(float strength, int beats, float periodSec);      // glitch
void heartbeat(float strength);                                // a pulse
void boom(float strength);                                     // explosion
void cut(float holdSec);                                       // instant, total silence
// gestures and taps
void gesture(const Key* keys, int n, float scale, uint16_t delayMs = 0);
void tap(uint8_t level, uint16_t ms);

// shared vocabulary
void kick(float level);                                        // the groove's kick, felt in the hands
void swell();                                                  // a slow breath for a moment of awe
void heartbeat();                                              // lub-dub
void confirmMute(bool muted);                                  // two soft taps = sound off, a rising tap = sound on

}  // namespace hx
