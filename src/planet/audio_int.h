#pragma once
#include "../core/music.h"
#include "scene.h"
#include <stdint.h>

namespace mp {
namespace snd {

// The block, the bus, the rng, the sample clock, solo tags and the conductor are shared (core/audio.h, core/music.h).
using namespace core::snd;

// nature.cpp
void natureRam();
void natureInit();
void natureBlock(Bus& b, int n, const Scene& s);
void natureFootstep(uint8_t surface, float strength);
void natureBump(uint8_t kind);
void natureThunder(float delaySec, float power, float close);
void natureFish(uint8_t kind, float arg);
void natureCritter(uint8_t kind, float dist);


}
}
