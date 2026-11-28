#pragma once
// Planet mods: /mp-sprites/planet.json replaces the planet's base colours (the time-of-day sky and light,
// the base materials, every biome's leaf, grass, stone, bark and rock ramps, the creature palette, the
// aurora). Everything the game lights and fogs follows from these, so a whole alien planet is one file.
// Missing keys keep Earth's colours; a file that can't be read is ignored entirely (never half-applied).
#include "../core/recipe.h"
namespace mp {
bool planetLoad();
bool planetApplyRecipe(const core::Recipe& r);   // an alien world (core/recipe.h), from Earth's colours
#ifdef HOST
bool planetWriteDefaults(const char* path);   // the current colours as planet.json (tools: the studio's starting point)
#endif
extern const char* const PLANET_BIOME_IDS[17];
}
