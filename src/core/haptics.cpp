#include "haptics.h"
#include <M5Unified.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace hx {
namespace {

struct HumState { float target, value, pulseHz, grit, phase; bool touched; float holdLevel, holdHz, holdGrit; };
HumState s_hum[HUM_COUNT];

enum EvKind : uint8_t { EV_POP, EV_THUD, EV_SWELL, EV_STUTTER, EV_HEART, EV_BOOM };
struct Event { uint8_t kind; float t, a, b, c; int n; };
const int MAX_EV = 10;
Event s_ev[MAX_EV];
int s_evN = 0;

struct Gesture { const Key* k; int n, i; uint32_t t0; uint8_t from; float scale; bool on; };
Gesture s_g[4];                    // a few gestures can overlap (a footstep over a thunder roll)
uint32_t s_tapUntil = 0;
uint8_t s_tap = 0;

float s_silence = 0.f;             // seconds of enforced quiet remaining
float s_out = 0.f;
float s_noise = 0.f, s_noiseT = 0.f;
uint32_t s_rng = 0x9E3779B9u;
int s_lastMotor = -1;
uint32_t s_lastWrite = 0;

float frand() { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return (s_rng & 0xFFFF) / 65535.f; }

void push(Event e) {
  if (s_silence > 0.f) return;
  if (s_evN < MAX_EV) { s_ev[s_evN++] = e; return; }
  int w = 0; for (int i = 1; i < MAX_EV; i++) if (s_ev[i].t > s_ev[w].t) w = i;   // replace the oldest
  s_ev[w] = e;
}

float evalEvent(Event &e, bool &alive) {
  float t = e.t;
  switch (e.kind) {
    case EV_POP:   alive = t < e.b * 6.f; return e.a * expf(-t / e.b);
    case EV_THUD:  alive = t < 0.6f; return e.a * expf(-t / 0.11f) * (0.75f + 0.25f * s_noise);
    case EV_BOOM:  alive = t < 1.4f; return e.a * (t < 0.03f ? t / 0.03f : expf(-(t - 0.03f) / 0.32f)) * (0.7f + 0.3f * s_noise);
    case EV_SWELL: {
      alive = t < e.b + e.c * 5.f;
      if (t < e.b) { float u = t / e.b; return e.a * u * u; }
      return e.a * expf(-(t - e.b) / e.c);
    }
    case EV_STUTTER: {
      alive = t < e.n * e.b;
      float ph = fmodf(t, e.b) / e.b;
      return ph < 0.45f ? e.a * (0.6f + 0.4f * s_noise) : 0.f;
    }
    case EV_HEART: {
      alive = t < 0.55f;
      float b1 = expf(-((t - 0.02f) * (t - 0.02f)) / 0.0012f);
      float b2 = 0.7f * expf(-((t - 0.21f) * (t - 0.21f)) / 0.0018f);
      return e.a * (b1 + b2);
    }
  }
  alive = false; return 0.f;
}

// An ERM motor does not spin below a threshold, so 0..1 is mapped above its floor; small changes aren't written.
void motor(float v) {
  int m = v < 0.03f ? 0 : (int)(62 + v * 193);
  if (m > 255) m = 255;
  if (m == s_lastMotor) return;
  uint32_t now = millis();
  if (m > 0 && s_lastMotor > 0 && (abs(m - s_lastMotor) < 5 || now - s_lastWrite < 4)) return;
  s_lastMotor = m;
  s_lastWrite = now;
  M5.Power.setVibration((uint8_t)m);
}

}  // namespace

void begin() {
  memset(s_hum, 0, sizeof(s_hum));
  for (Gesture &g : s_g) g.on = false;
  s_evN = 0; s_silence = 0; s_out = 0; s_lastMotor = -1; s_tapUntil = 0;
  M5.Power.setVibration(0);
}

void hum(Hum ch, float level, float pulseHz, float grit) {
  if (ch >= HUM_COUNT) return;
  HumState &h = s_hum[ch];
  if (level > h.target || !h.touched) h.target = level;
  h.pulseHz = pulseHz; h.grit = grit; h.touched = true;
}
void hold(Hum ch, float level, float pulseHz, float grit) {
  if (ch >= HUM_COUNT) return;
  s_hum[ch].holdLevel = level; s_hum[ch].holdHz = pulseHz; s_hum[ch].holdGrit = grit;
}

void pop(float s, float d)                { push({EV_POP, 0, s, d, 0, 0}); }
void thud(float s)                        { push({EV_THUD, 0, s, 0, 0, 0}); }
void boom(float s)                        { push({EV_BOOM, 0, s, 0, 0, 0}); }
void swell(float p, float r, float f)     { push({EV_SWELL, 0, p, r > 0.01f ? r : 0.01f, f > 0.01f ? f : 0.01f, 0}); }
void stutter(float s, int n, float per)   { push({EV_STUTTER, 0, s, per > 0.02f ? per : 0.02f, 0, n}); }
void heartbeat(float s)                   { push({EV_HEART, 0, s, 0, 0, 0}); }

void gesture(const Key* k, int n, float scale, uint16_t delayMs) {
  if (s_silence > 0.f) return;
  Gesture* slot = &s_g[0];
  for (Gesture &g : s_g) if (!g.on) { slot = &g; break; }
  *slot = {k, n, 0, millis() + delayMs, 0, scale, true};
}
void tap(uint8_t level, uint16_t ms) {
  uint32_t now = millis();
  if (level >= s_tap || now >= s_tapUntil) { s_tap = level; s_tapUntil = now + ms; }
}

void cut(float holdSec) {
  s_silence = holdSec;
  s_evN = 0;
  for (auto &h : s_hum) { h.value = 0; h.target = 0; h.holdLevel = 0; }
  for (Gesture &g : s_g) g.on = false;
  s_tapUntil = 0;
  s_out = 0;
  s_lastMotor = -1;
  motor(0);
}

void update(float dt) {
  s_noiseT += dt;
  if (s_noiseT > 0.033f) { s_noiseT = 0; s_noise = frand() * 2.f - 1.f; }
  if (s_silence > 0.f) {
    s_silence -= dt;
    for (auto &h : s_hum) { h.touched = false; h.target = 0; h.value = 0; }
    motor(0);
    return;
  }
  uint32_t now = millis();
  float quiet = 1.f;
  auto add = [&](float v) { v = v < 0 ? 0 : (v > 1 ? 1 : v); quiet *= 1.f - v; };
  // layers: a frame's hum, or what's held
  for (auto &h : s_hum) {
    bool held = !h.touched && h.holdLevel > 0.f;
    float tgt = h.touched ? h.target : (held ? h.holdLevel : 0.f);
    float hz = h.touched ? h.pulseHz : h.holdHz, grit = h.touched ? h.grit : h.holdGrit;
    float k = tgt > h.value ? 1.f - expf(-dt / 0.05f) : 1.f - expf(-dt / 0.18f);
    h.value += (tgt - h.value) * k;
    h.phase += hz * dt;
    if (h.phase > 1000.f) h.phase -= 1000.f;
    float mod = 1.f;
    if (hz > 0.f) { float s = 0.5f + 0.5f * sinf(h.phase * 6.2831853f); mod = 0.3f + 0.7f * s * s; }
    if (h.value > 0.002f) add(h.value * mod * (1.f + grit * 0.5f * s_noise));
    h.touched = false; h.target = 0;
  }
  // one-shots
  for (int i = 0; i < s_evN; ) {
    bool alive = true;
    float v = evalEvent(s_ev[i], alive);
    s_ev[i].t += dt;
    add(v);
    if (!alive) s_ev[i] = s_ev[--s_evN]; else i++;
  }
  // gestures and taps
  if (now < s_tapUntil) add(s_tap / 255.f);
  for (Gesture &g : s_g) {
    if (!g.on || (int32_t)(now - g.t0) < 0) continue;
    uint32_t e = now - g.t0;
    while (g.i < g.n && e >= g.k[g.i].ms) { e -= g.k[g.i].ms; g.from = g.k[g.i].level; g.t0 += g.k[g.i].ms; g.i++; }
    if (g.i >= g.n) { g.on = false; continue; }
    float u = (float)e / (float)(g.k[g.i].ms + 1);
    add((g.from + (g.k[g.i].level - g.from) * u) / 255.f * g.scale);
  }
  s_out = 1.f - quiet;
  motor(s_out);
}

float level() { return s_out; }

// ---------------- shared vocabulary ----------------
static const Key G_SWELL[]  = {{20, 500}, {85, 900}, {30, 900}, {0, 900}};
static const Key G_LUBDUB[] = {{175, 45}, {30, 90}, {125, 40}, {0, 220}};
static const Key G_MUTE[]   = {{120, 30}, {0, 70}, {120, 30}, {0, 40}};
static const Key G_UNMUTE[] = {{40, 60}, {150, 50}, {0, 60}};
void kick(float level) { tap((uint8_t)(70 + 90 * level), 38); }
void swell() { gesture(HX_G(G_SWELL), 1.f); }
void heartbeat() { gesture(HX_G(G_LUBDUB), 1.f); }
void confirmMute(bool muted) { if (muted) gesture(HX_G(G_MUTE), 1.f); else gesture(HX_G(G_UNMUTE), 1.f); }

}  // namespace hx
