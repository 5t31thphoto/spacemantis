#pragma once
#include <stdint.h>
#include "../core/audio.h"

// on core 0 and streamed to the Core2 speaker. The speaker can't do bass, so the haptic motor plays
// the low end (see haptics.*): kick, thunder, bumps and footsteps are felt, not heard.

namespace mp {

// The engine itself is shared by every world (core/audio.h).
using core::AUDIO_SR;
using core::audioSpeakerBegin;
using core::audioBeats;
using core::audioKick;
using core::audioGroove;
using core::audioSetMuted;
using core::audioMuted;
using core::audioRunning;
using core::audioRender;

constexpr float MUSIC_BPM = 96.f;

enum : uint8_t { BUMP_TREE, BUMP_ROCK, BUMP_WATER };
enum : uint8_t { FISH_CAST, FISH_PLOP, FISH_NIBBLE, FISH_BITE, FISH_HOOKSET, FISH_RUN, FISH_JUMP, FISH_SNAP, FISH_MISS, FISH_LANDED, FISH_STOW, FISH_SHUTTER, FISH_BUG, FISH_LIGHT };
void sfxFish(uint8_t kind, float arg);
enum : uint8_t { MOMENT_INTRO, MOMENT_RAINBOW, MOMENT_MURMUR, MOMENT_AURORA, MOMENT_GOLDEN, MOMENT_TEMPLE };
enum : uint8_t { CRIT_DEER, CRIT_RABBIT, CRIT_BIRDS, CRIT_BUTTERFLY, CRIT_DUCK, CRIT_BEAVER, CRIT_SQUIRREL, CRIT_SPLASH, CRIT_HERON };

void audioBegin();         // start (or switch the engine to) this world's sound

// game -> audio (lock-free, safe from the main loop)
void sfxFootstep(uint8_t surface, float strength);
void sfxBump(uint8_t kind);
void sfxThunder(float delaySec, float power, float close);
void sfxCritter(uint8_t kind, float dist);
void sfxMoment(uint8_t kind);



}
