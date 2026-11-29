// Size over speed here: this code runs per object or per frame, not per pixel or per sample, and the app shares
// flash with others (see README, "Footprint").
#pragma GCC optimize("Os")
#include "journey.h"
#include "universe.h"
#include "../core/mem.h"
#include "../core/route.h"
#include "../core/recipe.h"
#include <math.h>
#include <string.h>

namespace sea {

static BiomeParams* DEF = nullptr;            // runtime buffer (internal RAM: biomeAt is a hot path)

static const char* const NAMES[B_ALL_N] = {
    "CORAL GARDENS", "KELP CATHEDRAL", "SEAGRASS SHALLOWS",
    "THE BLUE DROP-OFF", "LIGHT CANYON", "BONE REEF",
    "LANTERN GARDEN", "ABYSSAL PLAIN", "BLACK SMOKERS",
    "THE SUNKEN CITY", "FIRE BENEATH", "JELLYFISH CATHEDRAL", "IRON GRAVEYARD",
    "BRINE LAKES", "AMETHYST DEEP", "UNDER THE ICE", "LEVIATHAN HALL"};
const char* biomeName(uint8_t b) { return b < B_ALL_N ? NAMES[b] : ""; }

typedef int R4[4][3];
static void ramp(float (&r)[4][3], const R4& c) { for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) r[i][k] = (float)c[i][k]; }
static void water(BiomeParams& b, int dr, int dg, int db, int mr, int mg, int mb, int br, int bg, int bb) {
    b.water[0][0] = dr; b.water[0][1] = dg; b.water[0][2] = db;
    b.water[1][0] = mr; b.water[1][1] = mg; b.water[1][2] = mb;
    b.water[2][0] = br; b.water[2][1] = bg; b.water[2][2] = bb;
}
static void absorb(BiomeParams& b, float r, float g, float bl) { b.absR = r; b.absG = g; b.absB = bl; }
static void glow(BiomeParams& b, int r, int g, int bl) { b.glow[0] = r; b.glow[1] = g; b.glow[2] = bl; }

// Shared ramps. Shadows lean cool, highlights lean warm, as in MantisPlanet's artist ramps.
static const R4 SAND_W   = {{60, 74, 96}, {138, 146, 146}, {206, 200, 172}, {248, 240, 210}};    // white coral sand
static const R4 SAND_G   = {{40, 46, 52}, {92, 92, 84}, {150, 142, 118}, {204, 194, 160}};      // grey-gold sand
static const R4 OOZE     = {{30, 30, 38}, {74, 70, 76}, {122, 116, 116}, {176, 170, 160}};      // pale abyssal ooze
static const R4 BASALT   = {{16, 16, 24}, {44, 42, 52}, {80, 76, 86}, {124, 118, 124}};
static const R4 REEFROCK = {{50, 40, 62}, {104, 86, 96}, {158, 132, 124}, {208, 186, 164}};
static const R4 GREYROCK = {{34, 38, 56}, {78, 82, 96}, {128, 130, 136}, {180, 180, 176}};
static const R4 KELP_R   = {{34, 28, 18}, {96, 72, 28}, {170, 128, 44}, {226, 196, 104}};
static const R4 GRASS_R  = {{18, 50, 40}, {46, 104, 50}, {104, 166, 66}, {178, 214, 104}};
static const R4 STONE_R  = {{40, 40, 58}, {90, 88, 100}, {146, 140, 140}, {200, 194, 180}};
static const R4 CORAL_R  = {{230, 90, 120}, {250, 150, 70}, {150, 90, 210}, {250, 220, 90}};   // pink, orange, violet, yellow

static void defineBiomes() {
    if (DEF) return;
    core::worldArray(DEF, B_ALL_N, true);   // (the world's: rebuilt every visit)
    if (!DEF) return;
    for (int i = 0; i < B_ALL_N; i++) {
        BiomeParams& b = DEF[i];
        memset(&b, 0, sizeof(b));
        b.floorBase = 20.f; b.mounds = 4.f; b.vis = 40.f; absorb(b, 6.f, 30.f, 60.f);
        water(b, 6, 24, 48, 20, 80, 120, 100, 190, 220);
        b.caust = 0.6f; b.shafts = 0.6f; b.snow = 0.2f; b.murk = 0.2f; b.surge = 0.4f; b.rockMix = 0.25f; b.bubbles = 0.3f;
        ramp(b.sed, SAND_G); ramp(b.rock, GREYROCK); ramp(b.flora, GRASS_R); ramp(b.stone, STONE_R); ramp(b.coral, CORAL_R);
        glow(b, 80, 230, 255);
        b.details = 0.2f; b.rocks = 0.2f;
    }
    BiomeParams* b;
    // ---------------- sunlit ----------------
    // Coral gardens: white sand, coral heads in every colour, reef fish, turtles, the crackle of snapping shrimp
    b = &DEF[B_REEF];      b->zone = 0; b->floorBase = 15.f; b->mounds = 4.f; b->dunes = 0.6f; b->ridges = 1.5f; b->rockMix = 0.3f;
                           b->vis = 62.f; absorb(*b, 7.f, 42.f, 90.f); water(*b, 6, 40, 72, 18, 112, 150, 120, 226, 232);
                           b->caust = 1.f; b->shafts = 0.8f; b->snow = 0.05f; b->murk = 0.1f; b->surge = 0.5f;
                           ramp(b->sed, SAND_W); ramp(b->rock, REEFROCK);
                           b->coral_ = 1.8f; b->anemone = 0.4f; b->sponge = 0.25f; b->rocks = 0.15f; b->grass = 0.1f; b->details = 0.45f;
                           b->fishReef = 1.f; b->fishSilver = 0.3f; b->turtle = 0.5f; b->manta = 0.25f; b->shark = 0.2f; b->dolphin = 0.25f; b->octopus = 0.15f; b->eel = 0.3f;
                           b->shrimp = 1.f;
    // Kelp cathedral: golden stalks to the surface, cathedral shafts, rockfish and garibaldi, a swell that sways it all
    b = &DEF[B_KELP];      b->zone = 0; b->floorBase = 24.f; b->mounds = 6.f; b->ridges = 3.f; b->rockMix = 0.45f;
                           b->vis = 38.f; absorb(*b, 5.f, 26.f, 34.f); water(*b, 4, 26, 34, 18, 82, 80, 96, 176, 150);
                           b->caust = 0.7f; b->shafts = 1.5f; b->snow = 0.15f; b->murk = 0.25f; b->surge = 0.9f;
                           { const R4 S = {{30, 34, 36}, {74, 72, 66}, {124, 116, 96}, {178, 166, 130}}; ramp(b->sed, S); }
                           ramp(b->rock, GREYROCK); ramp(b->flora, KELP_R);
                           b->kelp = 1.f; b->rocks = 0.4f; b->grass = 0.15f; b->anemone = 0.25f; b->details = 0.3f; b->coral_ = 0.08f;
                           b->fishReef = 0.4f; b->fishSilver = 0.7f; b->shark = 0.15f; b->whale = 0.1f; b->turtle = 0.1f; b->octopus = 0.2f; b->dolphin = 0.15f;
                           b->shrimp = 0.4f; b->whaleSong = 0.2f;
    // Seagrass shallows: a bright meadow over sand, rays and turtles grazing, a shark cruising the edge
    b = &DEF[B_SEAGRASS];  b->zone = 0; b->floorBase = 11.f; b->mounds = 2.f; b->dunes = 1.f; b->rockMix = 0.12f;
                           b->vis = 52.f; absorb(*b, 6.f, 36.f, 64.f); water(*b, 8, 46, 56, 26, 118, 116, 130, 222, 198);
                           b->caust = 1.2f; b->shafts = 0.6f; b->snow = 0.08f; b->surge = 0.7f;
                           ramp(b->sed, SAND_W);
                           b->grass = 1.f; b->rocks = 0.1f; b->details = 0.45f; b->coral_ = 0.05f;
                           b->turtle = 0.8f; b->manta = 0.45f; b->shark = 0.4f; b->fishReef = 0.3f; b->fishSilver = 0.4f; b->dolphin = 0.3f; b->crab = 0.3f;
                           b->shrimp = 0.5f;
    // ---------------- twilight ----------------
    // The blue drop-off: ledges stepping down into blue, jellyfish drifting, an octopus on the rocks
    b = &DEF[B_DROPOFF];   b->zone = 1; b->floorBase = 90.f; b->cliffs = 45.f; b->ridges = 10.f; b->mounds = 8.f; b->rockMix = 0.6f;
                           b->vis = 42.f; absorb(*b, 5.f, 24.f, 56.f); water(*b, 3, 10, 30, 10, 34, 78, 44, 100, 160);
                           b->caust = 0.2f; b->shafts = 0.4f; b->snow = 0.45f; b->murk = 0.2f; b->surge = 0.2f;
                           ramp(b->rock, BASALT);
                           b->rocks = 0.5f; b->pillars = 0.2f; b->sponge = 0.3f; b->anemone = 0.2f; b->coral_ = 0.15f; b->details = 0.2f;
                           b->jelly = 0.8f; b->octopus = 0.6f; b->shark = 0.3f; b->whale = 0.25f; b->fishSilver = 0.5f; b->coelacanth = 0.2f; b->manta = 0.2f;
                           b->whaleSong = 0.6f;
    // Light canyon: a winding gorge, light falling into it from far above, an anglerfish's lure in the shade
    b = &DEF[B_CANYON];    b->zone = 1; b->floorBase = 110.f; b->canyon = 60.f; b->ridges = 14.f; b->mounds = 6.f; b->rockMix = 0.55f;
                           b->vis = 36.f; absorb(*b, 5.f, 26.f, 50.f); water(*b, 2, 14, 18, 8, 50, 56, 40, 120, 112);
                           b->caust = 0.15f; b->shafts = 1.3f; b->snow = 0.4f; b->murk = 0.25f; b->surge = 0.15f;
                           { const R4 R = {{20, 30, 34}, {48, 64, 66}, {86, 104, 100}, {130, 146, 134}}; ramp(b->rock, R); }
                           b->pillars = 0.4f; b->rocks = 0.4f; b->sponge = 0.2f; b->anemone = 0.15f;
                           b->angler = 0.4f; b->fishSilver = 0.3f; b->eel = 0.4f; b->coelacanth = 0.3f; b->jelly = 0.3f;
    // Bone reef: a bleached reef, pale and quiet, jellyfish drifting over it like ghosts
    b = &DEF[B_BONEREEF];  b->zone = 1; b->floorBase = 60.f; b->mounds = 5.f; b->ridges = 3.f; b->rockMix = 0.3f;
                           b->vis = 46.f; absorb(*b, 14.f, 40.f, 60.f); water(*b, 12, 22, 36, 46, 72, 96, 130, 160, 180);
                           b->caust = 0.3f; b->shafts = 0.7f; b->snow = 0.3f; b->surge = 0.2f;
                           ramp(b->sed, OOZE);
                           { const R4 C = {{220, 222, 226}, {200, 206, 214}, {236, 232, 220}, {184, 192, 204}}; ramp(b->coral, C); }
                           b->coral_ = 1.f; b->details = 0.3f; b->rocks = 0.15f;
                           b->jelly = 0.9f; b->fishSilver = 0.2f; b->shark = 0.1f;
                           b->hush = 0.5f; b->eerie = 0.2f;
    // ---------------- midnight ----------------
    // Lantern garden: no sunlight reaches it; the corals make their own, and the fish carry lamps
    b = &DEF[B_LANTERN];   b->zone = 2; b->floorBase = 210.f; b->mounds = 10.f; b->ridges = 8.f; b->rockMix = 0.4f;
                           b->vis = 30.f; absorb(*b, 4.f, 20.f, 40.f); water(*b, 1, 5, 14, 4, 16, 38, 14, 40, 80);
                           b->caust = 0.f; b->shafts = 0.f; b->snow = 0.6f; b->murk = 0.2f; b->surge = 0.05f; b->glowAmt = 1.f;
                           ramp(b->rock, BASALT); ramp(b->sed, OOZE);
                           { const R4 C = {{80, 240, 160}, {120, 140, 255}, {210, 90, 240}, {90, 220, 255}}; ramp(b->coral, C); }
                           b->glowcoral = 1.8f; b->anemone = 0.4f; b->rocks = 0.3f; b->details = 0.4f;
                           b->fishGlow = 1.f; b->angler = 0.5f; b->jelly = 0.4f; b->octopus = 0.2f;
                           b->eerie = 0.3f;
    // Abyssal plain: soft ooze to the end of the light, marine snow falling forever, tripod fish waiting
    b = &DEF[B_ABYSS];     b->zone = 2; b->floorBase = 320.f; b->mounds = 3.f; b->dunes = 0.4f; b->rockMix = 0.08f;
                           b->vis = 30.f; absorb(*b, 4.f, 20.f, 40.f); water(*b, 1, 3, 10, 4, 10, 26, 12, 24, 54);
                           b->caust = 0.f; b->shafts = 0.f; b->snow = 1.f; b->murk = 0.15f; b->surge = 0.f; b->glowAmt = 0.3f;
                           ramp(b->sed, OOZE); ramp(b->rock, BASALT);
                           b->sponge = 0.5f; b->clams = 0.3f; b->bones = 0.12f; b->details = 0.45f; b->rocks = 0.1f;
                           b->tripod = 0.6f; b->isopod = 0.5f; b->fishDark = 0.4f; b->whale = 0.15f; b->angler = 0.3f;
                           b->eerie = 0.7f; b->hush = 0.6f; b->whaleSong = 0.3f;
    // Black smokers: chimneys pouring black water, shimmering heat, white crabs and tube worms
    b = &DEF[B_VENTS];     b->zone = 2; b->floorBase = 260.f; b->mounds = 12.f; b->ridges = 14.f; b->cones = 10.f; b->rockMix = 0.7f;
                           b->vis = 26.f; absorb(*b, 4.f, 18.f, 30.f); water(*b, 5, 5, 9, 18, 18, 26, 46, 46, 60);
                           b->caust = 0.f; b->shafts = 0.f; b->snow = 0.5f; b->murk = 0.45f; b->plumes = 1.f; b->glowAmt = 0.2f; b->bubbles = 0.8f;
                           ramp(b->rock, BASALT); { const R4 S = {{24, 22, 22}, {60, 54, 50}, {104, 92, 80}, {150, 136, 116}}; ramp(b->sed, S); }
                           b->vents = 2.f; b->rocks = 0.4f; b->details = 0.5f; b->anemone = 0.2f;
                           b->crab = 1.f; b->fishDark = 0.3f; b->octopus = 0.3f;
                           b->ventRumble = 1.f; b->eerie = 0.3f;
    // ---------------- specials ----------------
    // The sunken city (east): terraces and colonnades, coral on the steps, the light breaking into rainbows
    b = &DEF[B_RUINS];     b->zone = 0; b->floorBase = 34.f; b->terrace = 3.f; b->mounds = 4.f; b->rockMix = 0.5f;
                           b->vis = 50.f; absorb(*b, 6.f, 34.f, 56.f); water(*b, 4, 30, 34, 16, 96, 92, 90, 200, 180);
                           b->caust = 0.9f; b->shafts = 1.f; b->snow = 0.1f; b->surge = 0.4f; b->prism = 1.f;
                           { const R4 R = {{40, 54, 60}, {88, 108, 104}, {140, 158, 144}, {196, 208, 186}}; ramp(b->rock, R); ramp(b->stone, R); }
                           ramp(b->sed, SAND_W);
                           b->ruins = 1.f; b->monolith = 0.2f; b->coral_ = 0.4f; b->grass = 0.3f; b->anemone = 0.2f;
                           b->fishReef = 0.6f; b->turtle = 0.4f; b->nautilus = 0.3f; b->manta = 0.3f;
    // Fire beneath (southeast): basalt and lava, a volcano breathing a glowing green plume, crabs among the vents
    b = &DEF[B_VOLCANO];   b->zone = 1; b->floorBase = 140.f; b->cones = 36.f; b->ridges = 12.f; b->mounds = 6.f; b->rockMix = 0.8f;
                           b->vis = 30.f; absorb(*b, 4.f, 20.f, 32.f); water(*b, 8, 4, 8, 28, 16, 22, 70, 46, 50);
                           b->caust = 0.f; b->shafts = 0.f; b->snow = 0.5f; b->murk = 0.4f; b->lava = 1.f; b->plumes = 1.f; b->bubbles = 1.f;
                           ramp(b->rock, BASALT); ramp(b->sed, BASALT); glow(*b, 90, 255, 150);
                           b->basalt = 0.6f; b->rocks = 0.4f; b->vents = 0.9f; b->volcano = 1.f;
                           b->crab = 0.6f; b->fishDark = 0.3f;
                           b->ventRumble = 0.8f;
    // The jellyfish cathedral (south): open blue water and a bloom of glowing bells
    b = &DEF[B_JELLY];     b->zone = 1; b->floorBase = 300.f; b->mounds = 10.f; b->rockMix = 0.2f;
                           b->vis = 48.f; absorb(*b, 5.f, 24.f, 60.f); water(*b, 6, 4, 30, 20, 18, 84, 70, 70, 180);
                           b->caust = 0.f; b->shafts = 0.5f; b->snow = 0.3f; b->glowAmt = 0.6f; glow(*b, 220, 120, 255);
                           b->jelly = 3.f; b->fishSilver = 0.25f; b->whale = 0.1f;
                           b->hush = 0.3f; b->whaleSong = 0.4f;
    // The iron graveyard (southwest): rusted girders and broken hulls in murky water, eels in the pipes
    b = &DEF[B_WRECK];     b->zone = 1; b->floorBase = 70.f; b->mounds = 4.f; b->rockMix = 0.2f;
                           b->vis = 30.f; absorb(*b, 5.f, 24.f, 34.f); water(*b, 4, 16, 18, 18, 56, 60, 70, 130, 128);
                           b->caust = 0.2f; b->shafts = 0.8f; b->snow = 0.4f; b->murk = 0.45f;
                           { const R4 S = {{36, 34, 32}, {80, 72, 62}, {122, 110, 90}, {170, 156, 126}}; ramp(b->sed, S); }
                           { const R4 R = {{40, 22, 16}, {96, 50, 28}, {156, 86, 44}, {206, 140, 82}}; ramp(b->stone, R); }   // rust
                           b->wreck = 1.f; b->rocks = 0.2f; b->sponge = 0.2f; b->anemone = 0.3f;
                           b->eel = 0.5f; b->fishSilver = 0.5f; b->octopus = 0.3f; b->shark = 0.2f;
                           b->eerie = 0.5f;
    // Brine lakes (west): lakes on the seabed with their own shimmering surface, drowned trees, a toxic glow
    b = &DEF[B_BRINE];     b->zone = 1; b->floorBase = 110.f; b->mounds = 6.f; b->pools = 1.f; b->rockMix = 0.3f;
                           b->vis = 30.f; absorb(*b, 4.f, 22.f, 22.f); water(*b, 4, 14, 8, 14, 50, 34, 50, 120, 70);
                           b->caust = 0.f; b->shafts = 0.5f; b->snow = 0.3f; b->murk = 0.35f; b->brine = 1.f; glow(*b, 170, 255, 60);
                           { const R4 S = {{20, 30, 22}, {50, 66, 44}, {88, 104, 64}, {132, 146, 96}}; ramp(b->sed, S); }
                           b->deadtrees = 0.6f; b->bones = 0.2f; b->rocks = 0.2f;
                           b->eel = 0.3f; b->fishDark = 0.2f; b->isopod = 0.3f;
                           b->eerie = 0.6f;
    // Amethyst deep (northwest): violet crystal spires that glow and chime, blue fish in the light
    b = &DEF[B_CRYSTAL];   b->zone = 2; b->floorBase = 220.f; b->ridges = 20.f; b->mounds = 8.f; b->rockMix = 0.6f;
                           b->vis = 34.f; absorb(*b, 4.f, 18.f, 36.f); water(*b, 6, 3, 16, 28, 14, 56, 86, 50, 140);
                           b->caust = 0.f; b->shafts = 0.f; b->snow = 0.4f; b->glowAmt = 0.7f; glow(*b, 200, 120, 255);
                           { const R4 R = {{20, 14, 34}, {50, 36, 72}, {90, 70, 120}, {140, 116, 170}}; ramp(b->rock, R); }
                           { const R4 C = {{170, 90, 240}, {220, 140, 255}, {120, 70, 220}, {250, 200, 255}}; ramp(b->coral, C); }
                           b->crystals = 1.f; b->pillars = 0.3f; b->rocks = 0.3f;
                           b->fishGlow = 0.4f; b->jelly = 0.2f;
                           b->iceSong = 0.7f;
    // Under the ice (north): the surface is a shelf of ice, cracks of light in it, narwhals, snow falling up
    b = &DEF[B_POLAR];     b->zone = 0; b->floorBase = 46.f; b->mounds = 6.f; b->ridges = 8.f; b->rockMix = 0.4f;
                           b->vis = 70.f; absorb(*b, 7.f, 30.f, 50.f); water(*b, 6, 16, 34, 30, 70, 110, 150, 200, 230);
                           b->caust = 0.2f; b->shafts = 0.8f; b->snow = 0.5f; b->iceCeiling = 1.f; b->auroraBoost = 1.f;
                           { const R4 S = {{60, 70, 100}, {120, 136, 166}, {186, 200, 220}, {236, 244, 250}}; ramp(b->sed, S); }
                           { const R4 R = {{40, 50, 76}, {84, 100, 130}, {140, 160, 186}, {200, 216, 236}}; ramp(b->rock, R); ramp(b->stone, R); }
                           b->ice = 1.f; b->rocks = 0.3f; b->details = 0.2f;
                           b->narwhal = 0.8f; b->fishSilver = 0.3f; b->jelly = 0.3f; b->whale = 0.2f;
                           b->iceSong = 1.f;
    // Leviathan hall (northeast): pillars of a drowned temple, glyph stones, nautilus, and the serpent at home
    b = &DEF[B_LAIR];      b->zone = 2; b->floorBase = 260.f; b->mounds = 8.f; b->ridges = 10.f; b->terrace = 4.f; b->rockMix = 0.6f;
                           b->vis = 24.f; absorb(*b, 4.f, 18.f, 28.f); water(*b, 2, 8, 10, 8, 28, 30, 26, 70, 66);
                           b->caust = 0.f; b->shafts = 0.f; b->snow = 0.4f; b->murk = 0.3f; b->glowAmt = 0.4f; glow(*b, 90, 255, 220);
                           ramp(b->rock, BASALT);
                           { const R4 R = {{26, 34, 34}, {58, 70, 66}, {98, 110, 100}, {146, 156, 140}}; ramp(b->stone, R); }
                           b->pillars = 0.8f; b->monolith = 0.4f; b->ruins = 0.3f; b->rocks = 0.4f; b->details = 0.3f;
                           b->serpent = 1.f; b->nautilus = 0.6f; b->fishDark = 0.3f;
                           b->eerie = 1.f;
}

// ---------------- the journey: laid out by the shared route planner (core/route.h) ----------------
static uint32_t s_gen = 1;
static core::Route s_route;
uint32_t journeyGeneration() { return s_gen + s_route.gen; }
static void memoReset();
static constexpr float BLEND = 80.f;            // metres over which one biome becomes the next (the seabed shelves)
static float s_dsum = 0.f, s_dlen = 0.f;        // how deep you cruised through the current biome (fraction of its floor)
static int s_wish = 0;

static float s_bias[B_ORDINARY_N] = {1, 1, 1, 1, 1, 1, 1, 1, 1};   // an ocean's recipe leans its route
static bool s_biased = false;
static uint8_t pickInZone(const core::Route& r, int i, int zone, uint8_t avoid) {
    uint8_t c[3];
    int n = 0;
    for (int k = 0; k < B_ORDINARY_N; k++) if ((int)DEF[k].zone == zone && k != avoid) c[n++] = (uint8_t)k;
    if (!n) return (uint8_t)(zone * 3);
    float h = core::Route::hashf01(r.seed ^ (uint32_t)i * 0x9E3779B1u);
    if (!s_biased) return c[(int)(h * n) % n];
    float sum = 0.f;
    for (int k = 0; k < n; k++) sum += fmaxf(0.05f, s_bias[c[k]]);
    float x = h * sum;
    for (int k = 0; k < n; k++) { x -= fmaxf(0.05f, s_bias[c[k]]); if (x <= 0.f) return c[k]; }
    return c[n - 1];
}
// provisional: in the current biome's zone (the depth director refines it as you go)
static uint8_t pickNext(const core::Route& r, int i, int, uint8_t avoid) { return pickInZone(r, i, (int)(DEF[r.biome[r.cur]].zone + 0.5f), avoid); }
static uint8_t firstBiome(uint32_t seed) { return core::Route::hashf01(seed) < 0.55f ? B_REEF : B_KELP; }   // the dive begins in sunlight

static const core::RouteCfg ROUTE = {0x5EAD17u, 60.f, 700.f, 400.f, B_ORDINARY_N, 0.35f, 0.8f,
                                     {B_RUINS, B_VOLCANO, B_JELLY, B_WRECK, B_BRINE, B_CRYSTAL, B_POLAR, B_LAIR},
                                     firstBiome, pickNext, 0.45f, 1};   // (how strictly a heading must be held: core/route.h)

void journeyInit(uint32_t seed, float distance) {
    defineBiomes();
    memoReset();
    s_route.init(ROUTE, seed, distance);
    s_dsum = s_dlen = 0.f; s_wish = 0;
}

void journeyUpdate(float distance, float yaw, float moved, float depth) {
    core::Route& r = s_route;
    if (moved > 0.f) {
        float fb = fmaxf(6.f, DEF[r.biome[r.cur]].floorBase);
        s_dsum += fminf(1.2f, depth / fb) * moved; s_dlen += moved;
    }
    float into = r.into(distance);
    // the depth director: until the next biome starts being dreamt, it follows how deep you've been cruising
    if (s_dlen > 60.f) {
        float f = s_dsum / s_dlen;
        s_wish = f > 0.55f ? 1 : (f < 0.22f ? -1 : 0);
        if (into < 0.8f && r.cur + 1 < core::Route::MAXSEG && r.biome[r.cur + 1] < B_ORDINARY_N) {
            int zc = (int)(DEF[r.biome[r.cur]].zone + 0.5f);
            int want = zc + s_wish;
            want = want < 0 ? 0 : (want > 2 ? 2 : want);
            if ((int)(DEF[r.biome[r.cur + 1]].zone + 0.5f) != want) {
                r.biome[r.cur + 1] = pickInZone(r, r.cur + 1 + (int)(s_dlen * 0.01f), want, r.biome[r.cur]);
                r.gen++;
            }
        }
    }
    if (r.update(distance, yaw, moved)) s_dsum = s_dlen = 0.f;
}

static core::BiomeBlend<BiomeParams> s_blend;   // near a border, two biomes blended (core/route.h)
static void memoReset() { s_blend.reset(); s_gen++; }
// the ocean duo: the leader's route around where it is, and the follower taking it on (as on a planet)
int journeyExport(int& cur, uint8_t* biome, int n) {
    int base = s_route.cur - 4 < 0 ? 0 : s_route.cur - 4;
    if (base + n > core::Route::MAXSEG) n = core::Route::MAXSEG - base;
    for (int i = 0; i < n; i++) biome[i] = s_route.biome[base + i];
    cur = s_route.cur;
    return base;
}
void journeyMirror(int cur, int base, const uint8_t* biome, int n) {
    bool changed = cur != s_route.cur;
    for (int i = 0; i < n && base + i < core::Route::MAXSEG; i++) if (s_route.biome[base + i] != biome[i]) { s_route.biome[base + i] = biome[i]; changed = true; }
    if (cur >= 0 && cur < core::Route::MAXSEG) s_route.cur = cur;
    if (changed) { s_route.gen++; memoReset(); }
}

const BiomeParams& biomeAt(float D) {
    if (!DEF) defineBiomes();
    return s_blend.at(s_route, DEF, D, BLEND);
}
const BiomeParams& biomeDef(uint8_t b) { if (!DEF) defineBiomes(); return DEF[b < B_ALL_N ? b : 0]; }

uint8_t journeyBiome() { return s_route.biome[s_route.cur]; }
uint8_t biomeIdAt(float D) { return s_route.biome[s_route.segAt(D)]; }
float biomeStart(float D) { return s_route.start[s_route.segAt(D)]; }
float biomeEnd(float D) { return s_route.start[s_route.segAt(D) + 1]; }
void journeyForce(float D, uint8_t b) { s_route.biome[s_route.segAt(D)] = b; memoReset(); }
int journeyStreak() { return s_route.streak; }
int journeyOctant() { return s_route.streakOct; }
int journeyNextZoneWish() { return s_wish; }

void journeyRam() { s_route.ram(); }

// ---------------- an ocean world's recipe: the home sea's biomes kept, the world's own laid over them ----------------
static BiomeParams* s_home = nullptr;
static void tf3(float* c, const core::ColourTf& t) { t.apply(c); }
void journeyRecipe(const core::Recipe* r) {
    if (!DEF) defineBiomes();
    if (!DEF) return;
    if (!s_home) { core::worldArray(s_home, B_ALL_N, false); if (s_home) memcpy(s_home, DEF, sizeof(BiomeParams) * B_ALL_N); }
    else memcpy(DEF, s_home, sizeof(BiomeParams) * B_ALL_N);
    s_biased = false;
    for (float& b : s_bias) b = 1.f;
    if (r) {
        for (int k = 0; k < B_ORDINARY_N; k++) s_bias[k] = r->biomeW[k];
        s_biased = true;
        for (int b = 0; b < B_ALL_N; b++) {
            BiomeParams& p = DEF[b];
            for (int k = 0; k < 3; k++) tf3(p.water[k], r->water);
            for (int k = 0; k < 4; k++) { tf3(p.sed[k], r->ground); tf3(p.rock[k], r->ground); tf3(p.stone[k], r->ground); tf3(p.flora[k], r->leaf); tf3(p.coral[k], r->accent); }
            tf3(p.glow, r->light);
        }
    }
    memoReset();
}

}
