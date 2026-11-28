// The planet's sound on the shared engine: nature (nature.cpp) under the shared conductor, which this file cues
// from the scene (time of day, weather, the garden, the canyon, the karst) and strikes on the planet's moments.
#include "audio.h"
#include "audio_int.h"

namespace mp {
using namespace snd;

// ---------------- game -> audio events ----------------
enum : uint8_t { EV_STEP, EV_BUMP, EV_THUNDER, EV_CRITTER, EV_MOMENT, EV_FISH };

void sfxFootstep(uint8_t surface, float strength) { core::audioPost(EV_STEP, surface, strength); }
void sfxBump(uint8_t kind) { core::audioPost(EV_BUMP, kind); }
void sfxThunder(float delay, float power, float close) { core::audioPost(EV_THUNDER, 0, delay, power, close); }
void sfxCritter(uint8_t kind, float dist) { core::audioPost(EV_CRITTER, kind, dist); }
void sfxFish(uint8_t kind, float arg) { core::audioPost(EV_FISH, kind, arg); }
void sfxMoment(uint8_t kind) { core::audioPost(EV_MOMENT, kind); }

static void moment(uint8_t kind) {
    float root = musicRootHz();
    switch (kind) {
        case MOMENT_INTRO:   musicBell(dsp::midiHz(74), 0.5f); break;
        case MOMENT_RAINBOW: musicBell(root, 0.55f); musicBell(root * 1.5f, 0.35f); musicAweBoost(1.f); break;
        case MOMENT_MURMUR:  musicAweBoost(0.8f); break;
        case MOMENT_AURORA:  musicBell(root * 0.75f, 0.45f); musicAweBoost(1.f); break;
        case MOMENT_GOLDEN:  musicBell(root, 0.35f); musicAweBoost(0.6f); break;
        case MOMENT_TEMPLE:  musicBell(dsp::midiHz(43), 0.9f); musicBell(dsp::midiHz(55), 0.4f); musicAweBoost(0.7f); break;   // the temple bell
    }
}

static void event(const Ev& e) {
    switch (e.type) {
        case EV_STEP:    natureFootstep(e.a, e.x); break;
        case EV_BUMP:    natureBump(e.a); break;
        case EV_THUNDER: natureThunder(e.x, e.y, e.z); break;
        case EV_CRITTER: natureCritter(e.a, e.x); break;
        case EV_FISH:    natureFish(e.a, e.x); break;
        case EV_MOMENT:  moment(e.a); break;
    }
}

// ---------------- the conductor's cue: time of day picks the mode, a long steady walk builds a passage ----------------
static uint8_t pickMood(const Scene& s) {
    float tod = s.tod;
    if (s.storm > 0.4f || s.rain > 0.7f) return MOOD_STORM;
    if (s.japan > 0.5f) return MOOD_JAPAN;
    if (s.desert > 0.5f) return MOOD_CANYON;
    if (s.karst > 0.5f) return MOOD_KARST;
    if (tod > 0.84f || tod < 0.17f) return MOOD_NIGHT;
    if (tod < 0.33f) return MOOD_DAWN;
    if (tod < 0.62f) return MOOD_DAY;
    return MOOD_GOLD;
}

static void block(Bus& b, int n) {
    const Scene& s = g_scene;
    natureBlock(b, n, s);
    MusicCue c;
    c.t = s.t;
    c.walk = dsp::clampf((s.walkFor - 12.f) / 45.f, 0.f, 1.f) * dsp::clampf(s.speed / 0.5f, 0.4f, 1.f);
    c.dampA = 1.f - s.rain * 0.6f;
    c.dampB = 1.f - s.storm * 0.9f;
    c.night = s.tod > 0.84f || s.tod < 0.17f;
    c.hush = s.hush;                                    // the giants ask for quiet
    c.stillFor = s.stillFor;
    c.awe = s.awe;
    c.mood = pickMood(s);
    c.pluckBias = 0.3f * fmaxf(s.japan, s.karst);       // a koto phrase now and then in the garden
    c.padMuffle = 0.3f * s.forestNear;
    c.choirLevel = 0.05f;
    musicBlock(b, n, c);
}

// underwater dark when it storms, open and airy otherwise
static float reverbFb() { const Scene& s = g_scene; return 0.80f + 0.05f * s.fog + 0.04f * s.awe; }

static const Program PROGRAM = {"planet", natureInit, block, event, reverbFb, -1.f, MUSIC_BPM, 12000};

void audioBegin() { core::audioStart(&PROGRAM); }

}
