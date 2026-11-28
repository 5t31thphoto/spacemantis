#pragma once
// Hashes and value noise every dreamt world samples. Two kinds: periodic in direction (a panorama that closes
// into a 360 degree ring) and plain 2D (a floor you can fly down to and touch). The world seed salts both.
#include <stdint.h>

namespace core {

constexpr float kTau = 6.28318531f;
constexpr float PI_F = 3.14159265f;

inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}
inline float hashf(uint32_t x) { return (hash32(x) >> 8) * (1.0f / 16777216.0f); }
inline float wrapPi(float a) { return a - kTau * __builtin_floorf((a + PI_F) / kTau); }
// Map a world angle (radians, unbounded) onto a lattice that wraps every `period` cells.
inline float angU(float angle, int period) { return angle * ((float)period / kTau); }

// The world seed: 0 takes the default.
void noiseSeed(uint32_t seed);
uint32_t noiseSeedValue();

// 2D value noise, periodic in u with the given period. v is unbounded (distance / time). 0..1.
float vnoiseP(float u, float v, int period, uint32_t salt);
float fbmP(float u, float v, int period, int octaves, uint32_t salt);
// 2D value noise, not periodic. 0..1.
float vnoise2(float x, float y, uint32_t salt);
float fbm2(float x, float y, int octaves, uint32_t salt);

// The day: it turns with time (about ten minutes standing still) and a little with distance travelled.
struct SkyClock { float offset, perMetre, peak, rate; };   // start time of day, days per metre, the sun's noon height (rad), days per second
void skyClockSet(const SkyClock& c);
float dayClock(float timeSec, float distance);
inline float timeOfDayAt(float timeSec, float distance) { float c = dayClock(timeSec, distance); return c - (float)(int)c; }
void setTimeOfDay(float tod, float timeSec, float distance);    // previews / tests
// The sun's true height above the horizon (radians) along its arc: east at dawn, high through the south, west at dusk.
float sunPathElevation(float tod);

}
