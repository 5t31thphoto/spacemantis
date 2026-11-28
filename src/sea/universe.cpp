#include "universe.h"
#include <math.h>

namespace sea {


void universeInit(uint32_t seed) { core::noiseSeed(seed); core::skyClockSet(core::SkyClock{0.36f, 0.0002f, 1.05f, 1.f / 600.f}); }
uint32_t worldSeed() { return core::noiseSeedValue(); }



}
