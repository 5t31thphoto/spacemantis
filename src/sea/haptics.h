#pragma once
// The sea's feel, on the shared motor (core/haptics.h): the screw, the hull meeting things, sonar and its echo,
// pressure creaks, a storm far above, the scanner, the volcano breathing.
#include "../core/haptics.h"

namespace hx {
void bump(float strength);                        // the hull met something
void sonar();                                     // the ping leaves the hull
void echo(float strength);                        // ...and comes back
void creak(float depthK);                         // the hull complaining at depth
void thunder(float power);                        // a storm far above, muffled by the water
void scanTick(float level);                       // the scanner reading
void scanDone(bool fresh);                        // logged (a fresh entry gets a flourish)
void eruption(float power);                       // the volcano breathes
void engine(float throttle, float speed);         // continuous: the screw turning (per frame)
void rumble(float amount);                        // continuous: vents, turbulence (per frame)
}
