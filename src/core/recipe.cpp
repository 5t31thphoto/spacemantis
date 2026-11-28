#include "recipe.h"
#include "noise.h"
#include <string.h>
#include <math.h>
#include <stdio.h>

namespace core {

// ---------------- colour ----------------
static void toHsv(const float* c, float& h, float& s, float& v) {
    float r = c[0], g = c[1], b = c[2];
    float mx = fmaxf(r, fmaxf(g, b)), mn = fminf(r, fminf(g, b)), d = mx - mn;
    v = mx; s = mx > 0.f ? d / mx : 0.f;
    if (d <= 0.f) { h = 0.f; return; }
    if (mx == r) h = 60.f * fmodf((g - b) / d, 6.f);
    else if (mx == g) h = 60.f * ((b - r) / d + 2.f);
    else h = 60.f * ((r - g) / d + 4.f);
    if (h < 0.f) h += 360.f;
}
static void fromHsv(float h, float s, float v, float* c) {
    h = fmodf(h, 360.f); if (h < 0.f) h += 360.f;
    float C = v * s, X = C * (1.f - fabsf(fmodf(h / 60.f, 2.f) - 1.f)), m = v - C;
    float r = 0, g = 0, b = 0;
    if (h < 60) { r = C; g = X; } else if (h < 120) { r = X; g = C; } else if (h < 180) { g = C; b = X; }
    else if (h < 240) { g = X; b = C; } else if (h < 300) { r = X; b = C; } else { r = C; b = X; }
    c[0] = r + m; c[1] = g + m; c[2] = b + m;
}
void ColourTf::apply(float* c) const {
    if (identity()) return;
    float h, s, v;
    toHsv(c, h, s, v);
    s *= sat; if (s > 1.f) s = 1.f;
    v *= val; if (v > 255.f) v = 255.f;
    fromHsv(h + hue, s, v, c);
    for (int k = 0; k < 3; k++) c[k] += (tint[k] - c[k]) * tintAmt;
}

// ---------------- archetypes ----------------
#define TF(h, s, v, r, g, b, a) {h, s, v, {r, g, b}, a}
#define NOTF TF(0.f, 1.f, 1.f, 0, 0, 0, 0.f)
struct Arch {
    const char* name; const char* blurb; uint8_t weight;
    ColourTf leaf, grass, ground, water, sky, light, creature, accent;
    float biomeW[9];
    Climate cl;
    float dayOffset, daySpeed, sunPeak;   // dayOffset < 0: any time of day
    float cScale;
    uint8_t land[3], land2[3], sea[3], cloud[3];
    float seaCover, cloudCover, iceCaps;
    uint16_t value; uint8_t life;
};
static const Climate CL0 = {1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f};

// terrestrial (ordinary biomes: meadow, forest, lakes, highland, falls, autumn, marsh, birch, taiga)
static const Arch TERRA[] = {
    {"VERDANT", "GREEN AND TEMPERATE. EARTHLIKE.", 3,
     NOTF, NOTF, NOTF, NOTF, NOTF, NOTF, NOTF, NOTF,
     {1, 1, 1, 1, 1, 1, 1, 1, 1}, CL0, -1.f, 1.f, 0.95f, 1.f,
     {70, 130, 60}, {50, 95, 45}, {40, 90, 160}, {240, 240, 245}, 0.55f, 0.45f, 0.12f, 120, 2},
    {"AMETHYST JUNGLE", "VIOLET CANOPY UNDER TEAL SKIES.", 2,
     TF(170, 1.1f, 1.f, 0, 0, 0, 0), TF(160, 1.f, 1.f, 0, 0, 0, 0), TF(25, 1.f, 1.f, 0, 0, 0, 0), TF(-35, 1.1f, 1.f, 0, 0, 0, 0),
     TF(-30, 1.1f, 1.f, 0, 0, 0, 0), TF(0, 1.f, 1.f, 225, 205, 255, 0.15f), TF(150, 1.1f, 1.f, 0, 0, 0, 0), TF(70, 1.2f, 1.f, 0, 0, 0, 0),
     {0.6f, 1.7f, 1.2f, 0.7f, 1.1f, 0.5f, 1.4f, 0.6f, 0.f}, {1.2f, 1.25f, 1.3f, 1.f, 0.f, 0.f, 0.2f, 0.45f, 0.f}, -1.f, 1.f, 1.f, 1.15f,
     {115, 60, 160}, {70, 40, 115}, {40, 130, 140}, {235, 225, 250}, 0.45f, 0.55f, 0.05f, 260, 3},
    {"RUST DESERT", "OCHRE DUNES, THIN AIR, LITTLE WATER.", 2,
     TF(-60, 0.7f, 1.f, 0, 0, 0, 0), TF(-55, 0.8f, 1.1f, 0, 0, 0, 0), TF(0, 1.f, 1.f, 185, 95, 60, 0.35f), TF(-20, 1.f, 1.f, 70, 150, 150, 0.2f),
     TF(0, 1.f, 1.f, 235, 170, 140, 0.4f), TF(0, 1.f, 1.f, 255, 205, 165, 0.25f), TF(-25, 0.9f, 1.f, 0, 0, 0, 0), TF(-30, 1.f, 1.f, 0, 0, 0, 0),
     {1.5f, 0.3f, 0.2f, 1.7f, 0.4f, 0.8f, 0.1f, 0.2f, 0.f}, {0.3f, 0.4f, 0.4f, 1.3f, 0.f, 0.6f, 0.f, 0.f, 0.2f}, -1.f, 1.2f, 1.05f, 0.9f,
     {190, 100, 60}, {145, 78, 48}, {60, 95, 115}, {245, 225, 210}, 0.15f, 0.15f, 0.08f, 180, 1},
    {"GLACIAL", "ICE SHEETS AND A LOW, PALE SUN.", 2,
     TF(-20, 0.6f, 0.9f, 0, 0, 0, 0), TF(0, 0.5f, 1.15f, 220, 235, 245, 0.3f), TF(0, 0.8f, 1.05f, 0, 0, 0, 0), TF(0, 0.9f, 1.f, 170, 215, 235, 0.25f),
     TF(0, 1.f, 1.f, 190, 225, 245, 0.25f), TF(0, 1.f, 1.f, 220, 240, 255, 0.2f), TF(0, 0.7f, 1.1f, 0, 0, 0, 0), NOTF,
     {0.3f, 0.6f, 0.8f, 1.5f, 0.8f, 0.2f, 0.2f, 1.6f, 3.f}, {0.8f, 0.7f, 0.5f, 1.1f, 0.6f, 0.f, 0.1f, 0.f, 0.3f}, -1.f, 0.8f, 0.55f, 1.f,
     {225, 232, 240}, {150, 170, 185}, {55, 95, 140}, {245, 248, 255}, 0.35f, 0.35f, 0.6f, 170, 1},
    {"CRIMSON FOREST", "RED WOODS UNDER AN AMBER SKY.", 2,
     TF(-95, 1.1f, 1.f, 0, 0, 0, 0), TF(-70, 0.9f, 1.f, 0, 0, 0, 0), NOTF, NOTF,
     TF(0, 1.f, 1.f, 240, 180, 120, 0.25f), TF(0, 1.f, 1.f, 255, 200, 160, 0.2f), TF(30, 1.f, 1.f, 0, 0, 0, 0), TF(-40, 1.f, 1.f, 0, 0, 0, 0),
     {0.6f, 1.6f, 0.9f, 0.8f, 1.f, 2.5f, 0.7f, 1.2f, 0.3f}, {1.f, 1.2f, 0.8f, 1.f, 0.f, 0.f, 0.1f, 0.f, 0.1f}, -1.f, 1.f, 0.95f, 1.05f,
     {165, 50, 50}, {110, 40, 40}, {40, 80, 120}, {245, 225, 215}, 0.45f, 0.4f, 0.1f, 210, 2},
    {"GLOAMING", "ENDLESS DUSK. THE FOREST GLOWS.", 1,
     TF(80, 1.2f, 0.95f, 0, 0, 0, 0), TF(75, 1.1f, 0.95f, 0, 0, 0, 0), TF(40, 1.f, 0.9f, 0, 0, 0, 0), TF(40, 1.1f, 1.f, 0, 0, 0, 0),
     TF(0, 1.f, 1.f, 50, 35, 110, 0.35f), TF(0, 1.f, 1.f, 200, 170, 255, 0.25f), TF(100, 1.2f, 1.f, 0, 0, 0, 0), TF(120, 1.3f, 1.1f, 0, 0, 0, 0),
     {0.5f, 1.2f, 1.6f, 0.6f, 0.9f, 0.4f, 2.f, 0.8f, 0.2f}, {1.3f, 1.1f, 1.2f, 1.f, 0.f, 0.f, 0.3f, 1.f, 0.f}, 0.80f, 0.25f, 0.6f, 1.1f,
     {30, 95, 105}, {20, 55, 75}, {25, 30, 75}, {120, 110, 170}, 0.4f, 0.5f, 0.05f, 320, 3},
    {"GOLDEN SAVANNA", "WIDE GOLD GRASSLAND, FEW TREES.", 2,
     TF(-40, 0.85f, 1.f, 0, 0, 0, 0), TF(-50, 1.f, 1.15f, 0, 0, 0, 0), TF(-10, 1.f, 1.05f, 0, 0, 0, 0), NOTF,
     TF(0, 1.f, 1.f, 250, 235, 200, 0.2f), TF(0, 1.f, 1.f, 255, 235, 190, 0.15f), TF(-15, 1.f, 1.f, 0, 0, 0, 0), TF(-20, 1.f, 1.f, 0, 0, 0, 0),
     {2.5f, 0.4f, 0.6f, 1.3f, 0.6f, 0.7f, 0.3f, 0.5f, 0.f}, {0.6f, 0.45f, 1.4f, 0.8f, 0.f, 0.15f, 0.f, 0.f, 0.15f}, -1.f, 1.f, 1.05f, 1.2f,
     {200, 170, 80}, {150, 128, 60}, {50, 100, 140}, {250, 245, 235}, 0.35f, 0.3f, 0.08f, 160, 3},
    {"ASH WORLD", "VOLCANIC HAZE UNDER A RED SUN.", 1,
     TF(-80, 0.35f, 0.7f, 0, 0, 0, 0), TF(-60, 0.3f, 0.75f, 0, 0, 0, 0), TF(0, 0.7f, 0.6f, 60, 55, 60, 0.3f), TF(0, 0.6f, 0.9f, 70, 80, 80, 0.4f),
     TF(0, 0.8f, 1.f, 120, 110, 110, 0.45f), TF(0, 1.f, 1.f, 255, 165, 115, 0.3f), TF(-20, 0.7f, 1.f, 0, 0, 0, 0), TF(-30, 1.2f, 1.f, 0, 0, 0, 0),
     {0.5f, 0.5f, 0.5f, 2.2f, 1.4f, 0.5f, 0.3f, 0.3f, 0.3f}, {0.5f, 0.6f, 0.2f, 1.6f, 0.f, 0.1f, 0.35f, 0.2f, 0.3f}, -1.f, 1.f, 0.8f, 0.9f,
     {80, 75, 75}, {130, 60, 40}, {60, 70, 75}, {150, 145, 145}, 0.25f, 0.6f, 0.f, 240, 1},
    {"CORAL BLOOM", "PINK FORESTS OVER TURQUOISE LAKES.", 2,
     TF(-130, 0.9f, 1.1f, 0, 0, 0, 0), TF(-100, 0.7f, 1.05f, 0, 0, 0, 0), TF(-30, 1.f, 1.05f, 0, 0, 0, 0), TF(-30, 1.2f, 1.05f, 0, 0, 0, 0),
     TF(0, 1.f, 1.f, 200, 180, 240, 0.3f), TF(0, 1.f, 1.f, 255, 225, 240, 0.12f), TF(60, 1.f, 1.f, 0, 0, 0, 0), TF(0, 1.3f, 1.f, 0, 0, 0, 0),
     {1.4f, 0.8f, 1.3f, 0.7f, 1.f, 0.3f, 0.8f, 2.f, 0.f}, {1.2f, 1.f, 1.8f, 0.8f, 0.f, 0.f, 0.1f, 0.1f, 0.f}, -1.f, 1.f, 1.f, 1.f,
     {220, 130, 170}, {170, 100, 140}, {60, 155, 170}, {250, 235, 245}, 0.45f, 0.4f, 0.05f, 280, 3},
    {"AZURE", "BLUE FLORA, GREEN SEAS, A GOLDEN SKY.", 1,
     TF(110, 1.f, 1.f, 0, 0, 0, 0), TF(100, 0.9f, 1.f, 0, 0, 0, 0), TF(10, 1.f, 1.f, 0, 0, 0, 0), TF(-100, 1.1f, 1.f, 0, 0, 0, 0),
     TF(0, 1.f, 1.f, 235, 205, 160, 0.32f), TF(0, 1.f, 1.f, 255, 230, 180, 0.15f), TF(60, 1.f, 1.f, 0, 0, 0, 0), TF(150, 1.1f, 1.f, 0, 0, 0, 0),
     {0.8f, 1.4f, 1.4f, 1.2f, 1.5f, 0.5f, 0.8f, 0.8f, 0.3f}, {1.2f, 1.1f, 1.f, 1.1f, 0.f, 0.f, 0.15f, 0.2f, 0.f}, -1.f, 1.f, 1.f, 1.1f,
     {50, 90, 170}, {40, 60, 130}, {50, 140, 90}, {250, 240, 220}, 0.5f, 0.4f, 0.08f, 300, 2},
};
// oceans (sea biomes: reef, kelp, seagrass, drop-off, canyon, bone reef, lantern, abyss, vents)
static const Arch OCEAN[] = {
    {"TROPICAL OCEAN", "WARM, CLEAR WATER. REEFS LIKELY.", 3,
     NOTF, NOTF, NOTF, NOTF, NOTF, NOTF, NOTF, NOTF,
     {1.5f, 1.f, 1.3f, 1, 1, 1, 1, 1, 1}, CL0, -1.f, 1.f, 1.05f, 1.f,
     {200, 190, 140}, {80, 140, 80}, {30, 110, 190}, {245, 245, 250}, 0.93f, 0.4f, 0.05f, 150, 3},
    {"ABYSSAL OCEAN", "DARK, DEEP WATER OVER HOT VENTS.", 2,
     TF(0, 0.9f, 0.85f, 0, 0, 0, 0), TF(0, 0.9f, 0.85f, 0, 0, 0, 0), TF(0, 0.9f, 0.8f, 0, 0, 0, 0), TF(10, 1.f, 0.7f, 0, 0, 0, 0),
     TF(0, 1.f, 0.85f, 0, 0, 0, 0), NOTF, TF(20, 1.f, 1.f, 0, 0, 0, 0), NOTF,
     {0.4f, 0.7f, 0.6f, 1.5f, 1.2f, 1.f, 2.f, 2.f, 1.5f}, CL0, -1.f, 1.f, 0.9f, 1.2f,
     {60, 70, 80}, {40, 50, 60}, {15, 40, 95}, {210, 215, 225}, 0.98f, 0.5f, 0.02f, 220, 2},
    {"FROZEN OCEAN", "A SEA UNDER ICE. COLD AND STILL.", 2,
     TF(0, 0.5f, 1.f, 0, 0, 0, 0), TF(0, 0.6f, 1.f, 0, 0, 0, 0), TF(0, 0.7f, 1.05f, 0, 0, 0, 0), TF(-10, 0.9f, 1.f, 180, 220, 235, 0.25f),
     TF(0, 1.f, 1.f, 200, 230, 245, 0.25f), TF(0, 1.f, 1.f, 220, 240, 255, 0.2f), TF(0, 0.7f, 1.1f, 0, 0, 0, 0), NOTF,
     {0.5f, 1.2f, 0.6f, 1.4f, 1.f, 1.2f, 1.f, 1.f, 0.6f}, CL0, -1.f, 0.8f, 0.55f, 1.1f,
     {220, 230, 240}, {170, 190, 200}, {50, 90, 135}, {245, 248, 255}, 0.9f, 0.35f, 0.7f, 200, 1},
    {"VIOLET SEA", "GLOWING WATERS. SOMETHING SINGS.", 1,
     TF(120, 1.2f, 1.f, 0, 0, 0, 0), TF(110, 1.1f, 1.f, 0, 0, 0, 0), TF(40, 1.f, 1.f, 0, 0, 0, 0), TF(70, 1.1f, 1.f, 0, 0, 0, 0),
     TF(40, 1.f, 1.f, 0, 0, 0, 0), TF(80, 1.3f, 1.1f, 0, 0, 0, 0), TF(120, 1.2f, 1.f, 0, 0, 0, 0), TF(60, 1.2f, 1.f, 0, 0, 0, 0),
     {0.8f, 1.3f, 0.7f, 1.f, 1.f, 0.8f, 2.f, 1.f, 1.f}, CL0, -1.f, 1.f, 1.f, 1.1f,
     {140, 90, 170}, {90, 60, 130}, {80, 40, 150}, {235, 220, 250}, 0.92f, 0.45f, 0.04f, 320, 3},
    {"EMERALD SEA", "GREEN WATER AND KELP FORESTS.", 2,
     TF(-10, 1.2f, 1.f, 0, 0, 0, 0), TF(-10, 1.1f, 1.f, 0, 0, 0, 0), NOTF, TF(-70, 1.1f, 1.f, 0, 0, 0, 0),
     TF(-40, 1.f, 1.f, 0, 0, 0, 0), NOTF, TF(-20, 1.f, 1.f, 0, 0, 0, 0), NOTF,
     {1.f, 2.5f, 1.6f, 1.f, 0.8f, 0.6f, 0.8f, 0.6f, 0.6f}, CL0, -1.f, 1.f, 1.f, 1.f,
     {150, 170, 90}, {70, 120, 60}, {30, 130, 100}, {240, 248, 240}, 0.9f, 0.45f, 0.05f, 180, 3},
    {"ROSE SEA", "PINK WATER OVER BONE-WHITE REEFS.", 1,
     TF(-40, 1.f, 1.f, 0, 0, 0, 0), TF(-30, 1.f, 1.f, 0, 0, 0, 0), TF(0, 0.6f, 1.1f, 0, 0, 0, 0), TF(130, 1.f, 1.f, 0, 0, 0, 0),
     TF(120, 0.8f, 1.f, 0, 0, 0, 0), TF(0, 1.f, 1.f, 255, 220, 230, 0.15f), TF(60, 1.f, 1.f, 0, 0, 0, 0), TF(-20, 1.2f, 1.f, 0, 0, 0, 0),
     {2.f, 0.7f, 1.f, 1.f, 1.f, 1.6f, 0.8f, 0.8f, 0.8f}, CL0, -1.f, 1.f, 1.f, 1.f,
     {230, 210, 200}, {200, 150, 160}, {190, 90, 130}, {250, 235, 240}, 0.92f, 0.35f, 0.04f, 300, 2},
};
static constexpr int TERRA_N = sizeof(TERRA) / sizeof(TERRA[0]);
static constexpr int OCEAN_N = sizeof(OCEAN) / sizeof(OCEAN[0]);

static uint32_t s_h;
static float rnd() { s_h = hash32(s_h + 0x9E3779B9u); return (s_h >> 8) * (1.f / 16777216.f); }
static float jit(float a) { return (rnd() * 2.f - 1.f) * a; }

static void copyArch(Recipe& r, const Arch& a) {
    snprintf(r.typeName, sizeof r.typeName, "%s", a.name);
    snprintf(r.blurb, sizeof r.blurb, "%s", a.blurb);
    r.leaf = a.leaf; r.grass = a.grass; r.ground = a.ground; r.water = a.water;
    r.sky = a.sky; r.light = a.light; r.creature = a.creature; r.accent = a.accent;
    memcpy(r.biomeW, a.biomeW, sizeof r.biomeW);
    r.climate = a.cl;
    r.dayOffset = a.dayOffset; r.daySpeed = a.daySpeed; r.sunPeak = a.sunPeak;
    r.creatureScale = a.cScale;
    memcpy(r.land, a.land, 3); memcpy(r.land2, a.land2, 3); memcpy(r.sea, a.sea, 3); memcpy(r.cloud, a.cloud, 3);
    r.ice[0] = 240; r.ice[1] = 246; r.ice[2] = 252;
    r.seaCover = a.seaCover; r.cloudCover = a.cloudCover; r.iceCaps = a.iceCaps;
    r.probeValue = a.value; r.life = a.life;
    for (int k = 0; k < 3; k++) r.atmo[k] = (uint8_t)((a.cloud[k] + a.sea[k]) / 2);
}

void recipeEarth(Recipe& r, uint8_t kind) {
    memset(&r, 0, sizeof r);
    r.kind = kind;
    copyArch(r, kind == WK_OCEAN ? OCEAN[0] : TERRA[0]);
    r.dayOffset = -1.f;
}

void recipeMake(Recipe& r, uint8_t kind, uint32_t seed) {
    memset(&r, 0, sizeof r);
    r.seed = seed; r.kind = kind;
    s_h = hash32(seed ^ 0xA11E4u);
    const Arch* tab = kind == WK_OCEAN ? OCEAN : TERRA;
    int n = kind == WK_OCEAN ? OCEAN_N : TERRA_N;
    int total = 0;
    for (int i = 0; i < n; i++) total += tab[i].weight;
    int pick = (int)(rnd() * total), a = 0;
    for (; a < n - 1; a++) { pick -= tab[a].weight; if (pick < 0) break; }
    r.arch = (uint8_t)a;
    copyArch(r, tab[a]);
    // this world's own take on its kind
    ColourTf* tfs[8] = {&r.leaf, &r.grass, &r.ground, &r.water, &r.sky, &r.light, &r.creature, &r.accent};
    if (a != 0) for (ColourTf* t : tfs) { t->hue += jit(12.f); t->sat *= 1.f + jit(0.08f); }
    else { r.creature.hue = jit(25.f); r.accent.hue = jit(30.f); }       // even an earthlike world's animals aren't ours
    for (float& w : r.biomeW) w *= 0.75f + rnd() * 0.5f;
    if (r.dayOffset < 0.f) r.dayOffset = 0.22f + rnd() * 0.36f;        // arrive somewhere between morning and late afternoon
    r.daySpeed *= 0.8f + rnd() * 0.5f;
    r.creatureScale *= 0.9f + rnd() * 0.25f;
    r.seaCover = fminf(0.98f, fmaxf(0.f, r.seaCover + jit(0.08f)));
    r.cloudCover = fminf(0.9f, fmaxf(0.f, r.cloudCover + jit(0.12f)));
    r.iceCaps = fmaxf(0.f, r.iceCaps + jit(0.05f));
    for (int k = 0; k < 3; k++) {
        r.land[k] = (uint8_t)fminf(255.f, fmaxf(0.f, r.land[k] * (0.9f + rnd() * 0.2f)));
        r.land2[k] = (uint8_t)fminf(255.f, fmaxf(0.f, r.land2[k] * (0.9f + rnd() * 0.2f)));
    }
    r.probeValue = (uint16_t)(r.probeValue * (0.85f + rnd() * 0.3f));
    if (rnd() < 0.25f && r.life < 3) r.life++;
}

const char* lifeWord(uint8_t life) {
    static const char* const W[4] = {"SPARSE", "MODEST", "ABUNDANT", "TEEMING"};
    return W[life & 3];
}

}
