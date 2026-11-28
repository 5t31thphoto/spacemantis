#pragma once
#include <stdint.h>

#include "../core/noise.h"

namespace mp {

// Hashes, noise and the sky clock are shared by every world (core/noise.h).
using core::kTau;
using core::hash32;
using core::hashf;
using core::angU;
using core::vnoiseP;
using core::fbmP;
using core::dayClock;
using core::timeOfDayAt;
using core::setTimeOfDay;
using core::sunPathElevation;





void universeInit(uint32_t seed);
uint32_t worldSeed();


constexpr float LAKE_T = 0.665f;          // fewer, smaller lakes
float lakeField(float angle, float D);    // > LAKE_T is water
// The coast: where the sea begins along this direction (a curved bay open to the west), or 1e9 if no sea that way.
float oceanShore(float angle, float D);
constexpr float AZ_EAST = 0.f, AZ_SOUTH = 1.5707963f, AZ_WEST = 3.14159265f, AZ_NORTH = -1.5707963f;
bool paddyAt(float angle, float D);
float forestField(float angle, float D);  // 0 meadow .. 1 dense forest
float cloudCover(float D);                // 0 clear .. 1 overcast
float streamField(float angle, float D);
inline bool inStream(float angle, float D) { return streamField(angle, D) < 1.f; }

struct BiomeSample {
    float forest;
    float lake;
    bool isWater;
    bool isSolid;
};
BiomeSample sampleWorld(float angle, float D);

bool shouldFootstep(float distance, float speed);

}
