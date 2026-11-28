// Size over speed here: this code runs per event, not per pixel or per sample.
#pragma GCC optimize("Os")
#include "haptics.h"
#include <math.h>

namespace hx {

static const Key G_BUMP[]    = {{235, 30}, {150, 50}, {200, 25}, {60, 90}, {0, 120}};      // a clank, then the hull rings
static const Key G_SONAR[]   = {{200, 18}, {90, 60}, {30, 160}, {0, 120}};
static const Key G_ECHO[]    = {{110, 20}, {40, 80}, {0, 80}};
static const Key G_CREAK[]   = {{40, 120}, {95, 160}, {60, 90}, {110, 70}, {0, 200}};
static const Key G_THUNDER[] = {{40, 200}, {110, 200}, {60, 260}, {90, 200}, {30, 400}, {0, 500}};
static const Key G_SCANOK[]  = {{140, 30}, {0, 60}, {200, 40}, {0, 50}};
static const Key G_SCANNEW[] = {{120, 30}, {0, 50}, {170, 30}, {0, 50}, {230, 60}, {80, 200}, {0, 200}};
static const Key G_ERUPT[]   = {{60, 300}, {200, 400}, {140, 500}, {220, 300}, {90, 900}, {0, 900}};

void bump(float strength) { gesture(HX_G(G_BUMP), 0.45f + 0.55f * fminf(1.f, strength)); }
void sonar() { gesture(HX_G(G_SONAR), 1.f); }
void echo(float strength) { gesture(HX_G(G_ECHO), fmaxf(0.3f, fminf(1.f, strength))); }
void creak(float depthK) { gesture(HX_G(G_CREAK), 0.4f + 0.6f * fminf(1.f, depthK)); }
void thunder(float power) { gesture(HX_G(G_THUNDER), 0.3f + 0.5f * power); }
void scanTick(float level) { tap((uint8_t)(50 + 70 * level), 18); }
void scanDone(bool fresh) { if (fresh) gesture(HX_G(G_SCANNEW), 1.f); else gesture(HX_G(G_SCANOK), 0.8f); }
void eruption(float power) { gesture(HX_G(G_ERUPT), 0.5f + 0.5f * power); }
// The screw: a low hum that pulses with the blades, rising in rate with speed. Felt mostly at flank.
void engine(float throttle, float speed) {
    float lvl = throttle > 0.02f ? 0.05f + 0.12f * fminf(1.f, speed / 10.f) + (throttle > 0.75f ? (throttle - 0.75f) * 0.5f : 0.f) : 0.f;
    hold(HUM_ENGINE, lvl, 3.f + speed * 1.4f);
}
void rumble(float amount) { hold(HUM_RUMBLE, fminf(1.f, amount), 4.f, 0.5f); }

}
