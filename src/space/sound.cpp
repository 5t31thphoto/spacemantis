// Space's sound on the shared engine: the drive, each layer's hush, the nearness of heavy things, the beams,
// a voice for every verb, and the shared score (core/music.*), cued by how long and steadily you fly.
// Synthesized on the audio core from the cue the main loop writes each frame (SpaceCue) and the events it posts.
#include "sound.h"
#include "../core/music.h"
#include <math.h>

namespace sm {
using namespace core::snd;
using dsp::clampf;

SpaceCue g_spaceCue = {};

enum : uint8_t { TAG_S_DRIVE = 1, TAG_S_LAYER, TAG_S_BODY, TAG_S_PORTAL, TAG_S_BEAM, TAG_S_SFX };

// ---------------- continuous voices ----------------
static dsp::Saw s_drv[3];
static dsp::SVF s_drvF;
static float s_drvLvl = 0.f, s_drvHz = 140.f;
static uint32_t s_lay[4];
static float s_layLvl = 0.f, s_layLfo = 0.f;
static dsp::SVF s_layF, s_bodyF, s_portF, s_beamF;
static float s_bodyLvl = 0.f, s_portLvl = 0.f, s_beamLvl = 0.f, s_bodyPh = 0.f, s_portSweep = 0.f;
static dsp::Saw s_beamO;

// ---------------- one-shots ----------------
enum ShotKind : uint8_t { SH_TONE, SH_NOISE, SH_CHIRP, SH_SPARK };
struct Shot { bool on; uint8_t kind; float t, dur, f0, f1, amp, att, wet; uint32_t ph; dsp::SVF f; };
static Shot s_shot[10];

static void shot(uint8_t kind, float dur, float f0, float f1, float amp, float att = 0.004f, float wet = 0.35f, float delay = 0.f) {
  int w = 0;
  for (int i = 0; i < 10; i++) { if (!s_shot[i].on) { w = i; break; } if (s_shot[i].t > s_shot[w].t) w = i; }
  Shot& s = s_shot[w];
  s.on = true; s.kind = kind; s.t = -delay; s.dur = dur; s.f0 = f0; s.f1 = f1; s.amp = amp; s.att = att; s.wet = wet; s.ph = 0;
  s.f = dsp::SVF();
}
static void chord(const float* semis, int n, float base, float dur, float amp, float spread, float wet = 0.5f) {
  for (int i = 0; i < n; i++) shot(SH_TONE, dur, dsp::midiHz(base + semis[i]), dsp::midiHz(base + semis[i]), amp, 0.01f, wet, i * spread);
}

static void onSfx(uint8_t k, float a) {
  switch (k) {
    case SSFX_TAP:      shot(SH_TONE, 0.05f, 1800.f, 1500.f, 0.12f, 0.002f, 0.1f); break;
    case SSFX_DETENT:   shot(SH_NOISE, 0.02f, 3000.f, 3000.f, 0.15f, 0.001f, 0.f); break;
    case SSFX_FIRE:     shot(SH_CHIRP, 0.16f, 1700.f + 300.f * a, 300.f, 0.22f, 0.002f, 0.25f); shot(SH_NOISE, 0.06f, 2500.f, 900.f, 0.08f); break;
    case SSFX_HIT:      shot(SH_NOISE, 0.35f, 900.f, 200.f, 0.35f, 0.001f, 0.3f); break;
    case SSFX_BOOM:     shot(SH_NOISE, 1.4f, 700.f, 180.f, 0.5f, 0.002f, 0.6f); shot(SH_CHIRP, 0.8f, 260.f, 190.f, 0.2f); break;
    case SSFX_BEAM:     shot(SH_TONE, 0.25f, 520.f, 780.f, 0.12f, 0.02f, 0.4f); break;
    case SSFX_HAIL:     shot(SH_TONE, 0.09f, 1320.f, 1320.f, 0.14f); shot(SH_TONE, 0.12f, 1760.f, 1760.f, 0.14f, 0.004f, 0.35f, 0.11f); break;
    case SSFX_DOCK:     { static const float c[4] = {0, 4, 7, 12}; chord(c, 4, 64.f, 1.4f, 0.11f, 0.12f); } break;
    case SSFX_UNDOCK:   { static const float c[3] = {12, 7, 0}; chord(c, 3, 64.f, 0.9f, 0.1f, 0.1f); } break;
    case SSFX_GATE:     shot(SH_NOISE, 1.1f, 400.f, 4200.f, 0.25f, 0.2f, 0.6f); shot(SH_CHIRP, 0.9f, 300.f, 900.f, 0.1f, 0.1f); break;
    case SSFX_PORTAL:   shot(SH_NOISE, 1.8f, 5000.f, 250.f, 0.35f, 0.05f, 0.8f); shot(SH_SPARK, 1.6f, 2400.f, 3600.f, 0.08f, 0.1f, 0.8f); break;
    case SSFX_SCOOP:    shot(SH_NOISE, 1.2f, 600.f, 1600.f, 0.18f, 0.3f, 0.5f); break;
    case SSFX_PROBE:    // a sonar ping that comes back, then the world's name in three notes
      shot(SH_TONE, 0.6f, 1480.f, 1480.f, 0.2f, 0.002f, 0.7f);
      shot(SH_TONE, 0.5f, 1480.f, 1480.f, 0.07f, 0.002f, 0.7f, 0.42f);
      { static const float c[3] = {0, 7, 12}; chord(c, 3, 72.f, 0.7f, 0.08f, 0.16f, 0.6f); }
      break;
    case SSFX_BEAMDOWN: // the transporter: a rising shimmer and a chord settling under it
      shot(SH_SPARK, 2.6f, 1800.f, 4200.f, 0.1f, 0.3f, 0.7f, 0.9f);
      shot(SH_CHIRP, 2.4f, 330.f, 990.f, 0.1f, 0.4f, 0.6f, 0.9f);
      { static const float c[4] = {0, 7, 12, 16}; chord(c, 4, 60.f, 2.4f, 0.06f, 0.2f, 0.7f); }
      break;
    case SSFX_SUBDROP:  // the sub away: bubbles falling and a plum chord
      shot(SH_SPARK, 2.6f, 2600.f, 900.f, 0.12f, 0.2f, 0.6f, 1.0f);
      shot(SH_CHIRP, 2.2f, 520.f, 160.f, 0.1f, 0.3f, 0.6f, 1.0f);
      { static const float c[3] = {0, 3, 10}; chord(c, 3, 57.f, 2.2f, 0.06f, 0.25f, 0.7f); }
      break;
    case SSFX_BEAMUP:   shot(SH_SPARK, 1.4f, 4200.f, 1600.f, 0.1f, 0.01f, 0.7f); { static const float c[3] = {12, 7, 0}; chord(c, 3, 64.f, 1.2f, 0.07f, 0.12f); } break;
    case SSFX_SELL:     shot(SH_TONE, 0.18f, 2093.f, 2093.f, 0.12f); shot(SH_TONE, 0.3f, 2637.f, 2637.f, 0.12f, 0.004f, 0.4f, 0.09f); break;
    case SSFX_ALARM:    for (int i = 0; i < 3; i++) shot(SH_TONE, 0.14f, i & 1 ? 740.f : 988.f, i & 1 ? 740.f : 988.f, 0.13f, 0.004f, 0.2f, i * 0.18f); break;
    case SSFX_JOURNAL:  shot(SH_NOISE, 0.25f, 3500.f, 2000.f, 0.05f, 0.05f, 0.3f); break;
  }
}

static void event(const Ev& e) { if (e.type == 0) onSfx(e.a, e.x); else if (e.type == 1) { float r = musicRootHz(); musicBell(r * (e.x > 0.5f ? 1.5f : 1.f), 0.4f); musicAweBoost(fmaxf(musicAweBoostValue(), e.x)); } }

static void init() {
  for (int k = 0; k < 3; k++) { s_drv[k] = dsp::Saw(); s_drv[k].ph = rng.next(); }
  s_drvF = s_layF = s_bodyF = s_portF = s_beamF = dsp::SVF();
  s_drvLvl = s_layLvl = s_bodyLvl = s_portLvl = s_beamLvl = 0.f;
  s_drvHz = 140.f; s_layLfo = s_bodyPh = s_portSweep = 0.f;
  for (int k = 0; k < 4; k++) s_lay[k] = rng.next();
  for (Shot& s : s_shot) s.on = false;
}

static uint8_t pickMood(const SpaceCue& c) {
  if (c.danger > 0.5f) return MOOD_STORM;
  switch (c.layer) {
    case 0: return c.docked ? MOOD_GOLD : MOOD_DAY;
    case 1: return MOOD_KARST;       // the shallows: open, floating
    case 2: return MOOD_JAPAN;
    case 3: return MOOD_CANYON;
    default: return MOOD_NIGHT;      // the cove
  }
}

static void block(Bus& b, int n) {
  const SpaceCue& c = g_spaceCue;
  const float dtb = (float)n / core::AUDIO_SR;
  // the drive: three detuned saws, low-passed; the pitch climbs with speed
  float wantHz = 110.f + 160.f * c.speed;
  s_drvHz += (wantHz - s_drvHz) * 0.08f;
  float drvT = c.docked ? 0.f : 0.05f + 0.09f * c.throttle;
  s_drvLvl += (drvT - s_drvLvl) * 0.05f;
  s_drv[0].dph = dsp::inc(s_drvHz); s_drv[1].dph = dsp::inc(s_drvHz * 1.006f); s_drv[2].dph = dsp::inc(s_drvHz * 2.003f);
  s_drvF.set(420.f + 900.f * c.speed, 0.9f);
  // the layer: a breathing cluster of sines, lower and stranger the deeper you are
  static const float LAYER_ROOT[5] = {57.f, 52.f, 49.f, 45.f, 40.f};
  float root = dsp::midiHz(LAYER_ROOT[c.layer < 5 ? c.layer : 4] + 24.f);
  static const float CL[4] = {1.f, 1.5f, 2.f, 2.997f};
  uint32_t li[4];
  for (int k = 0; k < 4; k++) li[k] = dsp::inc(root * CL[k] * (c.layer >= 3 && k == 3 ? 1.059f : 1.f));
  float layT = (c.layer == 0 ? 0.025f : 0.04f + 0.012f * c.layer) * (c.docked ? 0.4f : 1.f);
  s_layLvl += (layT - s_layLvl) * 0.02f;
  s_layLfo += dtb * (0.07f + 0.05f * c.layer);
  float layMod = 0.6f + 0.4f * sinf(s_layLfo * 6.2831853f);
  // heavy bodies: a slow throb of filtered noise; portals: a tearing sweep; beams: a buzzing, singing line
  s_bodyLvl += (c.body * 0.22f - s_bodyLvl) * 0.05f;
  s_bodyPh += dtb * 1.3f;
  s_bodyF.set(240.f, 1.2f);
  s_portLvl += (c.portal * 0.25f - s_portLvl) * 0.05f;
  s_portSweep += dtb * (0.6f + 2.f * c.portal);
  s_portF.set(700.f + 1800.f * (0.5f + 0.5f * sinf(s_portSweep * 3.f)), 3.f);
  s_beamLvl += (c.beam * 0.12f - s_beamLvl) * 0.1f;
  s_beamO.dph = dsp::inc(440.f + 30.f * sinf(s_layLfo * 40.f));
  s_beamF.set(1200.f, 4.f);
  float bodyMod = 0.5f + 0.5f * sinf(s_bodyPh * 6.2831853f);
  for (int i = 0; i < n; i++) {
    float d = (s_drv[0].tick() + s_drv[1].tick() + 0.5f * s_drv[2].tick()) * 0.33f;
    float x = s_drvF.lp(d) * s_drvLvl * soloGain(TAG_S_DRIVE);
    float l = 0.f;
    for (int k = 0; k < 4; k++) { l += dsp::sine(s_lay[k]) * (k == 0 ? 1.f : 0.5f); s_lay[k] += li[k]; }
    l *= s_layLvl * layMod * soloGain(TAG_S_LAYER);
    float nz = rng.bi();
    float bd = s_bodyF.bp(nz) * s_bodyLvl * bodyMod * soloGain(TAG_S_BODY);
    float pt = s_portF.bp(nz) * s_portLvl * soloGain(TAG_S_PORTAL);
    float bm = s_beamF.bp(s_beamO.tick()) * s_beamLvl * soloGain(TAG_S_BEAM);
    b.dry[i] += x + l * 0.6f + bd + pt * 0.6f + bm;
    b.rev[i] += l * 0.8f + pt * 0.5f + bm * 0.4f + x * 0.15f;
  }
  // one-shots
  for (Shot& s : s_shot) {
    if (!s.on) continue;
    for (int i = 0; i < n; i++) {
      s.t += 1.f / core::AUDIO_SR;
      if (s.t < 0.f) continue;
      if (s.t >= s.dur) { s.on = false; break; }
      float u = s.t / s.dur;
      float env = (s.t < s.att ? s.t / s.att : 1.f) * (1.f - u) * (1.f - u);
      float hz = s.f0 + (s.f1 - s.f0) * u;
      float v;
      // (the sweep retunes its filter every 8 samples: a tanf per sample per shot was a spike the speaker could hear)
      if (s.kind == SH_NOISE) { if ((i & 7) == 0) s.f.set(hz, 1.4f); v = s.f.bp(rng.bi()) * 2.f; }
      else if (s.kind == SH_SPARK) { v = ((rng.next() & 63) == 0 ? rng.bi() : 0.f) * 3.f; if ((i & 7) == 0) s.f.set(hz, 6.f); v = s.f.bp(v) * 3.f; }
      else { s.ph += dsp::inc(hz); v = dsp::sine(s.ph); if (s.kind == SH_CHIRP) v = v > 0.f ? 0.7f : -0.7f; }
      v *= env * s.amp * soloGain(TAG_S_SFX);
      b.dry[i] += v;
      b.rev[i] += v * s.wet;
      b.dly[i] += v * s.wet * 0.4f;
    }
  }
  // the score: a long steady flight builds a passage; danger and docking hush it
  MusicCue m;
  m.t = c.t;
  m.walk = clampf((c.steady - 12.f) / 45.f, 0.f, 1.f) * clampf(c.speed / 0.5f, 0.4f, 1.f);
  m.dampA = 1.f - c.danger * 0.8f;
  m.dampB = c.docked ? 0.3f : 1.f;
  m.night = c.layer >= 4;
  m.hush = clampf(c.danger + c.portal * 0.5f, 0.f, 1.f);
  m.stillFor = c.speed < 0.02f ? 10.f : 0.f;
  m.awe = c.awe;
  m.mood = pickMood(c);
  m.pluckBias = c.layer == 2 ? 0.3f : 0.f;
  m.padMuffle = 0.1f * c.layer;
  m.choirLevel = 0.03f;
  musicBlock(b, n, m);
}

static float reverbFb() { const SpaceCue& c = g_spaceCue; return 0.84f + 0.025f * c.layer + 0.04f * c.awe; }   // space is the biggest room

static const Program PROGRAM = {"space", init, block, event, reverbFb, 0.38f, 88.f, (int)(core::AUDIO_SR * 60.f / 88.f * 0.75f) + 600};

void spaceSoundBegin() { core::audioStart(&PROGRAM); }
void spaceSfx(uint8_t kind, float arg) { core::audioPost(0, kind, arg); }

}
