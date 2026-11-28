#pragma once
#include "../core/music.h"
#include "scene.h"
#include <stdint.h>

namespace sea {
namespace snd {

// The block, the bus, the rng, the sample clock, solo tags and the conductor are shared (core/audio.h, core/music.h).
using namespace core::snd;

// Every sound has a tag, so the desktop tools can solo one (tools/host/sea/stems.sh).
enum : uint8_t {
    // the sea                         the sub                                     life
    TAG_SEA, TAG_WASH, TAG_RAIN,       TAG_ENGINE, TAG_BUBBLES, TAG_CREAK,         TAG_SHRIMP, TAG_WHALE, TAG_DOLPHIN,
    TAG_THUNDER, TAG_VENT, TAG_ERUPT,  TAG_BUMP, TAG_SONAR, TAG_SCAN, TAG_UI,     TAG_NARWHAL, TAG_SEAL, TAG_SERPENT,
    TAG_CHIME, TAG_EERIE, TAG_INTRO,   TAG_TRIM, TAG_BOLT,
    TAG_N
};

// ocean.cpp
void oceanInit();
void oceanBlock(Bus& b, int n, const Scene& s);
void oceanBump(float strength);
void oceanThunder(float delaySec, float power);
void oceanCritter(uint8_t kind, float dist);
void oceanUi(uint8_t kind);
void oceanSonar(float delay, float strength);
void oceanMoment(uint8_t kind);


}
}
