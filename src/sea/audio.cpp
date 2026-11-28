// The sea's sound on the shared engine: the water, the sub and its life (ocean.cpp) under the shared conductor,
// which this file cues from the dive (biome, depth, zone) and strikes on the sea's moments.
#include "audio.h"
#include "audio_int.h"
#include "journey.h"

namespace sea {
using namespace snd;

// ---------------- game -> audio events ----------------
enum : uint8_t { EV_BUMP, EV_THUNDER, EV_CRITTER, EV_MOMENT, EV_UI, EV_SONAR };

void sfxBump(float s) { core::audioPost(EV_BUMP, 0, s); }
void sfxThunder(float delay, float power) { core::audioPost(EV_THUNDER, 0, delay, power); }
void sfxCritter(uint8_t kind, float dist) { core::audioPost(EV_CRITTER, kind, dist); }
void sfxMoment(uint8_t kind) { core::audioPost(EV_MOMENT, kind); }
void sfxUi(uint8_t kind) { core::audioPost(EV_UI, kind); }
void sfxSonar(float delay, float strength) { core::audioPost(EV_SONAR, 0, delay, strength); }

static void moment(uint8_t kind) {
    float root = musicRootHz();
    switch (kind) {
        case MOMENT_INTRO:  musicBell(dsp::midiHz(74), 0.5f); break;
        case MOMENT_BIOME:  musicBell(root, 0.3f); musicBell(root * 1.5f, 0.2f); musicAweBoost(fmaxf(musicAweBoostValue(), 0.45f)); break;   // a new place
        case MOMENT_AURORA: musicBell(root * 0.75f, 0.45f); musicAweBoost(1.f); break;
        case MOMENT_BLOOM:  musicBell(root * 2.f, 0.3f); musicAweBoost(0.8f); break;
        case MOMENT_ERUPT:  musicAweBoost(0.7f); break;
        case MOMENT_PRISM:  musicBell(root, 0.5f); musicBell(root * 1.25f, 0.35f); musicBell(root * 1.5f, 0.3f); musicAweBoost(1.f); break;
        case MOMENT_DEEPER: musicBell(root * 0.5f, 0.6f); musicAweBoost(0.6f); break;
    }
}

static void event(const Ev& e) {
    switch (e.type) {
        case EV_BUMP:    oceanBump(e.x); break;
        case EV_THUNDER: oceanThunder(e.x, e.y); break;
        case EV_CRITTER: oceanCritter(e.a, e.x); break;
        case EV_MOMENT:  moment(e.a); oceanMoment(e.a); break;
        case EV_UI:      oceanUi(e.a); break;
        case EV_SONAR:   oceanSonar(e.x, e.y); break;
    }
}

// ---------------- the conductor's cue: the biome and the depth pick the mode; the deep keeps it hushed ----------------
static uint8_t pickMood(const Scene& s) {
    uint8_t m;
    bool nightSurf = (s.tod > 0.84f || s.tod < 0.17f) && s.depth < 60.f;
    switch (s.biome) {
        case B_RUINS: m = MOOD_JAPAN; break;                      // the in scale over the drowned city
        case B_VOLCANO: case B_WRECK: case B_BRINE: m = MOOD_CANYON; break;
        case B_POLAR: case B_JELLY: m = MOOD_KARST; break;        // open, floating gong scale
        case B_KELP: case B_DROPOFF: m = MOOD_DAY; break;         // dorian
        case B_REEF: case B_SEAGRASS: m = MOOD_DAWN; break;       // lydian, bright
        case B_CANYON: case B_BONEREEF: m = MOOD_GOLD; break;     // aeolian
        default: m = MOOD_NIGHT; break;                           // the midnight zone: phrygian shadow
    }
    if (s.zone > 1.5f) m = s.biome == B_CRYSTAL ? MOOD_KARST : MOOD_NIGHT;
    if (nightSurf && m != MOOD_JAPAN) m = MOOD_NIGHT;
    if (s.storm > 0.5f && s.depth < 30.f) m = MOOD_STORM;
    return m;
}

static void block(Bus& b, int n) {
    const Scene& s = g_scene;
    oceanBlock(b, n, s);
    MusicCue c;
    c.t = s.t;
    c.walk = dsp::clampf((s.cruiseFor - 12.f) / 45.f, 0.f, 1.f) * dsp::clampf(s.speed / 4.f, 0.4f, 1.f);   // a long steady cruise
    c.dampA = 1.f - s.storm * 0.6f;
    c.dampB = 1.f;
    c.night = s.tod > 0.84f || s.tod < 0.17f || s.zone > 1.5f;     // the deep is always night
    c.hush = s.hush;
    c.stillFor = s.stillFor;
    c.awe = s.awe;
    c.mood = pickMood(s);
    c.pluckBias = 0.3f * (s.biome == B_RUINS ? 1.f : 0.f);         // a koto phrase now and then in the drowned city
    c.padMuffle = 0.45f * dsp::clampf(s.depth / 250.f, 0.f, 1.f);  // the deep muffles it
    c.choirLevel = 0.022f;                                          // under the sea it rose over everything at the planet's 0.05
    musicBlock(b, n, c);
}

// the sea is a big room: a long tail that grows with depth and awe
static float reverbFb() { const Scene& s = g_scene; return 0.83f + 0.05f * dsp::clampf(s.depth / 150.f, 0.f, 1.f) + 0.04f * s.awe; }

static const Program PROGRAM = {"sea", oceanInit, block, event, reverbFb, 0.42f, MUSIC_BPM, (int)(AUDIO_SR * 60.f / MUSIC_BPM * 0.75f) + 600};   // the echo: a dotted eighth at the score's tempo, with room for the wow

void audioBegin() { core::audioStart(&PROGRAM); }

}
