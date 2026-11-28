#include "haptics.h"
#include <M5Unified.h>
#include <math.h>

namespace hx {

static const Key G_GRASS[]  = {{45, 20}, {60, 25}, {25, 35}, {0, 45}};
static const Key G_FOREST[] = {{55, 18}, {75, 22}, {45, 25}, {0, 45}};            // a softer crunch
static const Key G_STONE[]  = {{95, 14}, {40, 30}, {0, 40}};                       // firm, not sharp
static const Key G_MUD[]    = {{40, 35}, {70, 35}, {25, 45}, {0, 55}};             // squish swells
static const Key G_WET[]    = {{45, 22}, {55, 30}, {0, 45}};
static const Key G_SPLASH[] = {{60, 25}, {85, 30}, {40, 40}, {0, 60}};             // wading
static const Key G_SNOW[]   = {{40, 25}, {70, 30}, {35, 35}, {0, 50}};             // crunch
static const Key G_SAND[]   = {{40, 25}, {55, 30}, {0, 45}};
static const Key G_ICE[]    = {{90, 15}, {0, 40}};
static const Key* const STEP[] = {G_GRASS, G_FOREST, G_STONE, G_MUD, G_WET, G_SPLASH, G_SNOW, G_SAND, G_ICE};
static const int STEP_N[] = {3, 4, 2, 4, 3, 4, 4, 3, 2};
static const Key G_BUMP[]    = {{230, 40}, {130, 60}, {50, 80}, {0, 110}};
static const Key G_THUNDER[] = {{50, 160}, {150, 120}, {80, 170}, {210, 90}, {120, 260}, {70, 320}, {0, 480}};
static const Key G_CRACK[]   = {{255, 16}, {150, 26}, {235, 20}, {90, 40}, {0, 50}};
static const Key G_HOOVES[]  = {{120, 14}, {0, 90}, {105, 14}, {0, 95}, {85, 13}, {0, 100}, {65, 12}, {0, 110}, {45, 12}, {0, 60}};
static const Key G_BITE[]    = {{200, 30}, {200, 160}, {90, 80}, {0, 60}};
static const Key G_HOOKSET[] = {{255, 20}, {255, 70}, {0, 50}};
static const Key G_SNAP[]    = {{255, 10}, {255, 40}, {0, 30}, {120, 20}, {0, 120}};
static const Key G_KICK[]    = {{170, 15}, {170, 35}, {40, 40}, {150, 15}, {150, 30}, {0, 60}};   // a double pulse

void footstep(uint8_t surface, float strength) {
    if (surface > 8) surface = 0;
    gesture(STEP[surface], STEP_N[surface], 0.6f + 0.5f * strength);
}
void bump() { gesture(HX_G(G_BUMP), 1.f); }
void thunder(float power, float close) {
    if (close > 0.45f) gesture(HX_G(G_CRACK), 0.6f + 0.4f * power);
    gesture(HX_G(G_THUNDER), 0.35f + 0.65f * power * (0.5f + 0.5f * close), close > 0.45f ? 120 : 0);   // the roll follows the crack
}
void hooves(float dist) { gesture(HX_G(G_HOOVES), fmaxf(0.3f, 1.f - dist * 0.05f)); }
void rain(float amount) {
    if (amount < 0.05f) return;
    if ((esp_random() & 1023u) < (uint32_t)(amount * 140.f)) tap((uint8_t)(55 + (esp_random() & 31u)), 9);
}
void wind(float storm, float gust) { hold(HUM_RUMBLE, storm * gust * 0.35f, 3.f + gust * 5.f, 0.6f); }
void fishTick(float level) { tap((uint8_t)(70 + 80 * level), 30); }
void fishBite() { gesture(HX_G(G_BITE), 1.f); }
void fishHookSet() { gesture(HX_G(G_HOOKSET), 1.f); }
void fishKick(float strength) { gesture(HX_G(G_KICK), 0.4f + 0.6f * strength); }
void fishSnap() { gesture(HX_G(G_SNAP), 1.f); }
void fishTension(float t, float risk, bool on) {
    float line = 0.f;
    if (on && t >= 0.12f) {
        line = 0.15f + 0.55f * fminf(1.f, t);
        if (risk > 0.3f) line = ((millis() / 45) & 1) ? fminf(1.f, line + 0.35f) : 0.05f;   // about to go: a rapid stutter
    }
    hold(HUM_LINE, line);
}

}
