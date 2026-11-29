#pragma once
// ============================================================
//  The other pilot, for the worlds below (signals). Space owns the radio and registers this link at boot; a
//  planet or a sea talks to the pilot it came down with through it, never through the radio itself.
//  Messages are small (<= DUO_MAX bytes) and may be lost: everything sent through here repeats or is re-sent.
// ============================================================
#include <stdint.h>

namespace core {

constexpr int DUO_MAX = 240;
struct DuoLink {
    bool (*together)();                                  // in a shared sky with another pilot right now
    bool (*anchor)();                                    // this device holds the anchor (ties go its way)
    const char* (*peer)();                               // their callsign
    const char* (*me)();                                 // yours
    void (*send)(uint8_t kind, const void* p, int n);    // to them
    int (*recv)(uint8_t& kind, void* p, int max);        // the next message for the world below (0: none)
};
void duoLinkSet(const DuoLink* l);
const DuoLink* duoLink();                                // nullptr: no radio (or no session)

}  // namespace core
