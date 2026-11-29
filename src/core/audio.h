#pragma once
// The sound engine every world shares: synthesized live at 24 kHz on core 0 and streamed to the Core2 speaker.
// A world plugs in a Program (its own voices: the wind and birds, the sea, the hum of space); the conductor
// (music.*), the master bus (reverb, tape echo, limiter, the speaker's high-pass), the event queue, mute and the
// speaker task are here, once. The speaker can't do bass, so the motor plays the low end (core/haptics.*).
#include <stdint.h>
#include "dsp.h"

namespace core {

constexpr int AUDIO_SR = 24000;

namespace snd {

constexpr int BLOCK = 512;          // ~21 ms: enough slack that a busy frame can't starve the speaker
struct Bus { float dry[BLOCK], rev[BLOCK], dly[BLOCK]; };

extern dsp::Rng rng;
extern uint32_t samples;            // samples rendered since the current program started
// The engine steps down to keep the speaker fed when the CPU is short (0: everything). The sound task sets it when it
// finds the speaker's queue empty and clears it after a few calm seconds; every change fades. 1: the music's thinned
// voices rest and its saws go without band-limiting (core/music.cpp). A world's program may read it to thin its own.
extern uint8_t lean;

// Game -> audio events (lock-free, posted from the main loop, run on the audio core). Each program reads its own.
struct Ev { uint8_t type, a; float x, y, z; };

// One world's sound.
struct Program {
    const char* name;
    void (*init)();                 // voices to their start state (on the audio core, at a switch)
    void (*block)(Bus& b, int n);   // add this block's voices, the score included (musicBlock with the world's cue)
    void (*event)(const Ev& e);
    float (*reverbFb)();            // the size of the room, per block
    float reverbDamp;               // < 0: the reverb's own default
    float bpm;
    int delaySamples;               // the tape echo's length
};

// Every sound can carry a tag so the desktop tools can solo it (tools/host/sea/stems.sh). On the device
// soloGain() is a constant 1 and costs nothing.
#ifdef HOST
extern int g_solo;                  // -1: everything
inline float soloGain(int tag) { return (g_solo < 0 || g_solo == tag) ? 1.f : 0.f; }
#else
inline constexpr float soloGain(int) { return 1.f; }
#endif

}  // namespace snd

void audioSpeakerBegin();                     // right after M5.begin(), before other allocations
// Start the engine with a program, or (already running) cross to another: the speaker fades out, the new world's
// voices and the conductor start fresh, and it fades back in.
void audioStart(const snd::Program* p);
const snd::Program* audioProgram();
void audioPost(uint8_t type, uint8_t a, float x = 0.f, float y = 0.f, float z = 0.f);

float audioBeats();     // musical beats as heard right now (output latency compensated)
float audioKick();      // 0..1: the groove has a kick (the motor plays it on the beat)
float audioGroove();    // 0..1: how much groove
// Mute silences the speaker only: the engine keeps running, so the music clock still drives the motor.
void audioSetMuted(bool muted);
bool audioMuted();
bool audioRunning();    // false: the sound task couldn't start (no internal RAM for its stack)

// One engine block (the audio task calls this; the host harnesses call it to make WAVs).
void audioRender(int16_t* out, int n);

}
