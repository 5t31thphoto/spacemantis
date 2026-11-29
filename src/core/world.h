#pragma once
// The worlds and the handoff between them. Space is home; a planet's surface and an ocean's depths are worlds you
// go down to and come back from. The director (src/main.cpp) runs one at a time; a world asks to leave with
// worldGo() and the switch happens between frames. The ticket carries the world's recipe down and the haul back.
#include <stdint.h>
#include "recipe.h"

namespace core {

enum WorldId : uint8_t { W_SPACE = 0, W_PLANET, W_SEA, W_NONE = 255 };

// What a trip down brought back (exploration data is safe in the pilot log; specimens ride in the hold).
struct Haul {
    uint32_t data;            // exploration data, in credits
    uint16_t scans;           // creatures scanned
    uint16_t species;         // ...of them new to the log
    uint8_t fish, bugs;       // specimens in the hold
    uint16_t fishValue, bugValue;   // what they'll fetch at a station
};

// A sprite in flash: 8-bit indexed with a palette (px8, pal) or straight RGB565 (px16). 0 is transparent.
struct Sprite { uint16_t w, h; const uint16_t* pal; const uint8_t* px8; const uint16_t* px16;
    uint16_t at(int u, int v) const { return px16 ? px16[v * w + u] : (px8[v * w + u] ? pal[px8[v * w + u]] : 0); } };

struct Ticket {
    uint8_t to;               // W_PLANET / W_SEA
    Recipe recipe;
    char worldName[24];       // the world's name in space ("KESSLER IV")
    uint32_t worldKey;        // a stable key for this world (journal, codex)
    Sprite ship;              // the ship you came down from (it comes back for you)
    Haul haul;                // filled in while you're down there
    uint8_t duo;              // 1: from a shared sky (signals): the other pilot may come down to this world too
};
extern Ticket g_ticket;

void worldGo(uint8_t to);     // switch at the end of this frame
uint8_t worldPending();       // W_NONE: nothing asked
void worldClearPending();
// Is the director (src/main.cpp) running? Standalone desktop tests of one world have none: a trip down comes
// straight back up.
void worldDirectorOn();
bool worldDirector();

// the hardware, once (M5, speaker, screen, IMU, motor, SD card, the shared frame and display, the sound switch)
void boot();

}
