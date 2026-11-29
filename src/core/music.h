#pragma once
// The score every world shares: minimalist ambient dub that comes in tides. A long steady walk (or cruise, or
// flight) builds a passage with at most two voices on stage; stillness lets it dissolve back into the world's own
// sound. Each world tells the conductor what's going on through a MusicCue, once per block.
#include "audio.h"

namespace core {
namespace snd {

// Modes (each a set of chords and a pentatonic for the plucks).
enum : uint8_t { MOOD_DAWN, MOOD_DAY, MOOD_GOLD, MOOD_NIGHT, MOOD_STORM, MOOD_JAPAN, MOOD_CANYON, MOOD_KARST, MOOD_N };
// Solo tags of the score's voices (soloGain), apart from every world's own tags.
enum : uint8_t { TAG_M_DRONE = 200, TAG_M_PAD, TAG_M_STAB, TAG_M_SHAKER, TAG_M_KICK, TAG_M_BASS, TAG_M_PLUCK, TAG_M_BELL, TAG_M_CHOIR };

struct MusicCue {
    float t;            // seconds into this world (the intro fades the score in; nothing builds in the first 30 s)
    float walk;         // 0..1: how long and steadily you've been moving (the energy that builds a passage)
    float dampA, dampB; // multipliers on that energy (weather)
    bool night;         // night keeps it hushed: half energy, no kick, no shaker or bass on stage
    float hush;         // 0..1: something asks for quiet
    float stillFor;     // seconds standing still: past 3 s the passage lets go
    float awe;          // 0..1: a moment (bells, choir)
    uint8_t mood;       // MOOD_*: read at each chord change
    float pluckBias;    // a phrase of plucks now and then even between passages (a garden, a drowned city)
    float padMuffle;    // 0..1 darkens the pad (dense forest, deep water)
    float choirLevel;   // the choir's level at full awe
};

void musicReserve();                               // its buffers, in internal RAM (once, at boot)
void musicInit(float bpm);                         // a fresh conductor (a new world)
void musicBlock(Bus& b, int n, const MusicCue& c);
// moments: a world's moment handler strikes bells and lifts the awe
void musicBell(float hz, float amp);
float musicRootHz();                               // the current chord's root, three octaves up (bells sit on it)
void musicAweBoost(float v);                       // the awe swells to v (and fades over ~25 s)
float musicAweBoostValue();
float musicKick();
float musicGroove();
float musicDelaySamples();
#ifdef HOST
void musicDebugPassage(uint8_t stageMask);          // desktop tools only: hold a full passage with these voices
uint8_t musicDebugAllVoices();
#endif

}
}
