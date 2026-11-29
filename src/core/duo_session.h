#pragma once
// ============================================================
//  Two pilots on one world below (signals): the part every world shares. A planet's surface and an ocean's
//  depths each keep their own dream in step their own way (planet/duo.inc, sea/duo.inc); this is the rest:
//   - who leads the dream: one rule both devices apply to the same two claims, so they always agree
//     (down here alone a while: you lead; just arrived: you follow whoever leads; a tie goes to the anchor)
//   - presence (heard lately), their position and doings (~10 Hz), their clock (the follower takes it on)
//   - gestures: a wave, "come over here"
//   - scans: the second pilot to scan a species CONFIRMS it (a bonus each; the logbook credits both)
//   - gifts: a specimen offered until it's taken (or the offer lapses)
//  Everything repeats: the radio loses things.
// ============================================================
#include <stdint.h>

namespace core {

enum : uint8_t { DUO_SURF = 1, DUO_SCAN, DUO_GIFT, DUO_WORLD = 16 };   // kinds from DUO_WORLD up are the world's own
enum : uint8_t { DUOF_LEAVING = 1, DUOF_BEAMING = 2, DUOF_FOLLOWING = 4, DUOF_WANT_FIELD = 8, DUOF_LIGHTS = 16 };
enum : uint8_t { DUOG_WAVE = 1, DUOG_COME = 2 };
enum : uint8_t { DUOC_UNSURE = 0, DUOC_LEAD, DUOC_FOLLOW };

struct DuoSurf {                  // where I am and what I'm doing
    uint32_t world;
    float x, y, z, yaw, pitch, D, t, downFor, speed;
    uint8_t gesture, gestureKind, flags, giftTaken, claim, pad[3];
};

struct DuoSession {
    bool on, here;
    uint32_t heardMs;
    DuoSurf them;
    float downT;
    int8_t leader;                // -1 undecided, 1 me, 0 them
    bool met;                     // they appeared this frame
    uint8_t gesture, gestureKind, seenGesture;
    float waveT, comeT, pulseT, arriveT, offerT, giftT, giftSendT, surfT;
    uint32_t theirScans[24]; int theirScanN;
    uint32_t myScans[24]; int myScanN;
    uint32_t confirmed[16]; int confirmedN;
    uint8_t giftId, giftPending, giftWhat, offerId, offerWhat, lastOffer, taken;
    void (*toast)(const char* a, const char* b, float sec);
    void (*onWorld)(uint8_t kind, const uint8_t* p, int n);   // the world's own messages
    void (*onGift)(uint8_t what, int delta);                  // a specimen into (+1) / out of (-1) my hold
};

void duoBegin(DuoSession& d, bool on, void (*toast)(const char*, const char*, float),
              void (*onWorld)(uint8_t, const uint8_t*, int), void (*onGift)(uint8_t, int));
// Every frame. `mine`: my position and doings (world, x..speed, flags); the session fills in the rest and sends it.
void duoStep(DuoSession& d, float dt, const DuoSurf& mine);
float duoDistance(const DuoSession& d, float x, float y);
float duoClockError(const DuoSession& d, float myT);          // their clock (now) minus mine
const char* duoPeerName();
const char* duoMyName();
void duoSendWorld(uint8_t kind, const void* p, int n);
void duoWave(DuoSession& d);
void duoCallOver(DuoSession& d);
bool duoOffer(DuoSession& d, uint8_t what);                    // a specimen (0 fish, 1 bug) held out to them
void duoTake(DuoSession& d);                                  // take what they hold out
void duoScanned(DuoSession& d, uint32_t speciesKey, const char* name);   // after the world logged it

}  // namespace core
