#pragma once
#include <stdint.h>

// Hashes, noise and the clock the whole ocean shares.
// Two kinds of noise: periodic in direction (for the far panorama, which closes into a 360 degree ring, as in
// MantisPlanet) and plain 2D over the seabed (for the floor you can fly down to and touch).

#include "../core/noise.h"

namespace sea {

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
using core::PI_F;
using core::wrapPi;
using core::vnoise2;
using core::fbm2;





void universeInit(uint32_t seed);
uint32_t worldSeed();


// The compass. Bearings grow to your right (clockwise from above), east = 0: south = +pi/2, west = pi, north = -pi/2.
constexpr float AZ_EAST = 0.f, AZ_SOUTH = 1.5707963f, AZ_WEST = 3.14159265f, AZ_NORTH = -1.5707963f;

}
