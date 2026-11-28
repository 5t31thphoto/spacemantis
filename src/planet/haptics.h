#pragma once
// The planet's feel, on the shared motor (core/haptics.h): footsteps shaped per surface, bumps, thunder,
// a deer's hooves, rain on your hands, a storm's wind, and the fishing line.
#include "../core/haptics.h"

namespace hx {
void footstep(uint8_t surface, float strength);   // shaped per surface (grass, forest, stone, mud, wet, splash, snow, sand, ice)
void bump();                                      // walked into something solid
void thunder(float power, float close);           // crack (close) and a long roll
void hooves(float dist);                          // a deer bolting
void rain(float amount);                          // drops on your hands (per frame)
void wind(float storm, float gust);               // a faint rumble only in a storm (per frame)
void fishTick(float level);                       // a nibble at the bobber
void fishBite();                                  // the bobber goes under
void fishHookSet();                               // the hook bites home
void fishKick(float strength);                    // the fish shakes its head / kicks
void fishSnap();                                  // the line breaks
void fishTension(float tension, float breakRisk, bool on);   // the line, held: rumble with tension, stutter near breaking
}
