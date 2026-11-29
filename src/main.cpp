// SpaceMantis: one firmware, three worlds on one engine (src/core).
//   space   (src/space)  - home: fly, trade, thread gates down through subspace; PROBE worlds, take EXCURSIONs
//   planet  (src/planet) - a terrestrial world's surface (MantisPlanet): walk, fish, jar bugs, scan creatures
//   sea     (src/sea)    - an ocean world's depths (Seadiver): dive the sub, scan what lives there
// The director runs one world at a time. A world asks to leave with core::worldGo(); the switch happens here,
// between frames: the old world lets go of its buffers (core::worldRelease), the new one takes the ticket.
#include <M5Unified.h>
#include "core/world.h"
#include "core/mem.h"

namespace sm { void spaceBoot(); void spaceFrame(); void spaceReturn(); void spaceBackground(); }
namespace mp { void planetEnter(const core::Ticket& tk); void planetFrame(); void planetLeave(); }
namespace sea { void seaEnter(const core::Ticket& tk); void seaFrame(); void seaLeave(); }

static uint8_t s_world = core::W_SPACE;

static void leaveWorld() {
    if (s_world == core::W_PLANET) mp::planetLeave();
    else if (s_world == core::W_SEA) sea::seaLeave();
    if (s_world != core::W_SPACE) core::worldRelease();    // the planet's / the sea's buffers go back
}

static void enterWorld(uint8_t w) {
    s_world = w;
    if (w == core::W_PLANET) mp::planetEnter(core::g_ticket);
    else if (w == core::W_SEA) sea::seaEnter(core::g_ticket);
    else sm::spaceReturn();
}

void setup() {
    core::boot();
    core::worldDirectorOn();
    sm::spaceBoot();
}

void loop() {
    switch (s_world) {
        case core::W_PLANET: mp::planetFrame(); sm::spaceBackground(); break;   // (the other pilot, if any, still hears you)
        case core::W_SEA: sea::seaFrame(); sm::spaceBackground(); break;
        default: sm::spaceFrame(); break;
    }
    uint8_t next = core::worldPending();
    if (next != core::W_NONE) {
        core::worldClearPending();
        if (next != s_world) { leaveWorld(); enterWorld(next); }
    }
}
