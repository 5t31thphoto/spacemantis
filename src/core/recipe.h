#pragma once
// World recipes: what kind of world a planet is, made from its seed alone (the same world every visit until the
// universe is wiped). A recipe is an archetype (Amethyst Jungle, Rust Desert, Abyssal Ocean, ...) jittered by
// the seed, and it drives everything about the world at once:
//   * the colours: transforms applied to the dreamt world's base (Earth's, or the sea's) palettes: leaves,
//     grass, ground, water, sky, the light of its sun, its creatures, its flowers
//   * the land: which biomes the route favours and the climate (lakes, snow, sand, mist, glowing moss)
//   * the day: how fast it turns, when you arrive, how high its sun climbs
//   * how it looks from orbit: land, sea, ice and cloud colours and coverage (space draws the sphere with these)
//   * what a probe pays and what it says
#include <stdint.h>

namespace core {

enum WorldKind : uint8_t { WK_NONE = 0, WK_TERRA, WK_OCEAN, WK_GAS };

// A colour transform: rotate the hue, scale saturation and value, then lean toward a tint.
struct ColourTf {
    float hue;            // degrees
    float sat, val;       // multipliers
    uint8_t tint[3];
    float tintAmt;        // 0..1
    void apply(float* rgb) const;
    bool identity() const { return hue == 0.f && sat == 1.f && val == 1.f && tintAmt == 0.f; }
};

// The land's dials (multipliers / additions to every biome's own values).
struct Climate {
    float lakes, forest, flowers, rocks;        // multipliers
    float snow, desert, mist, glow, wind;       // additions (0..1)
};

struct Recipe {
    uint32_t seed;
    uint8_t kind;              // WK_*
    uint8_t arch;              // archetype within the kind
    char typeName[28];         // "AMETHYST JUNGLE"
    char blurb[44];            // what the probe says about it
    // colours
    ColourTf leaf, grass, ground, water, sky, light, creature, accent;
    // the land
    float biomeW[9];           // the route's weights for the world's ordinary biomes (1 = as on Earth / the home sea)
    Climate climate;
    // the day
    float dayOffset, daySpeed, sunPeak;
    // creatures
    float creatureScale;       // alien fauna run bigger or smaller
    // from orbit
    uint8_t land[3], land2[3], sea[3], ice[3], cloud[3], atmo[3];
    float seaCover, cloudCover, iceCaps;
    // value
    uint16_t probeValue;       // exploration data (credits) for the first probe
    uint8_t life;              // 0 sparse .. 3 teeming
};

// Make the recipe for a world. kind WK_TERRA or WK_OCEAN (gas giants get an orbit look only).
void recipeMake(Recipe& r, uint8_t kind, uint32_t seed);
const char* lifeWord(uint8_t life);
// Earth: no change at all (the planet's own demo world and the tests).
void recipeEarth(Recipe& r, uint8_t kind);

}
