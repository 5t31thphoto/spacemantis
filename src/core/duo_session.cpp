#include "duo_session.h"
#include "duo.h"
#include "world.h"
#include "logbook.h"
#include "haptics.h"
#include <Arduino.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <initializer_list>

namespace core {

struct DuoScanMsg { uint32_t key; char name[20]; uint8_t confirm, pad[3]; };
struct DuoGiftMsg { uint8_t id, what, pad[2]; };
static const uint16_t CONFIRM_BONUS = 40;

static bool has(const uint32_t* a, int n, uint32_t k) { for (int i = 0; i < n; i++) if (a[i] == k) return true; return false; }
static void add(uint32_t* a, int& n, int cap, uint32_t k) { if (!has(a, n, k) && n < cap) a[n++] = k; }
static void send(uint8_t k, const void* p, int n) { if (const DuoLink* l = duoLink()) l->send(k, p, n); }
const char* duoPeerName() { const DuoLink* l = duoLink(); return l ? l->peer() : "THE OTHER PILOT"; }
const char* duoMyName() { const DuoLink* l = duoLink(); return l ? l->me() : "YOU"; }
void duoSendWorld(uint8_t kind, const void* p, int n) { send(kind, p, n); }
static void say(DuoSession& d, const char* a, const char* b, float sec) { if (d.toast) d.toast(a, b, sec); }

void duoBegin(DuoSession& d, bool on, void (*toast)(const char*, const char*, float),
              void (*onWorld)(uint8_t, const uint8_t*, int), void (*onGift)(uint8_t, int)) {
    memset(&d, 0, sizeof d);
    d.on = on && duoLink() != nullptr;
    d.leader = -1;
    d.toast = toast; d.onWorld = onWorld; d.onGift = onGift;
}

static uint8_t claimOf(const DuoSession& d) { return d.leader == 1 ? DUOC_LEAD : d.leader == 0 ? DUOC_FOLLOW : (d.downT > 2.f ? DUOC_LEAD : DUOC_UNSURE); }

static void confirm(DuoSession& d, uint32_t key, const char* name, bool mineFirst) {
    add(d.confirmed, d.confirmedN, 16, key);
    logbook().data += CONFIRM_BONUS; g_ticket.haul.data += CONFIRM_BONUS;
    if (mineFirst) logCredit(g_ticket.worldKey, key, name, duoMyName(), duoPeerName());
    else logCredit(g_ticket.worldKey, key, name, duoPeerName(), duoMyName());
    char b[44], c[44];
    if (mineFirst) { snprintf(b, sizeof b, "CONFIRMED BY %s", duoPeerName()); say(d, name, b, 2.6f); }
    else { snprintf(b, sizeof b, "CONFIRMED +%dCR", CONFIRM_BONUS); snprintf(c, sizeof c, "FOUND BY %s", duoPeerName()); say(d, b, c, 2.6f); }
    hx::swell(0.5f, 0.1f, 0.4f);
}

static void receive(DuoSession& d) {
    const DuoLink* l = duoLink();
    if (!l) return;
    uint8_t kind; alignas(4) uint8_t buf[DUO_MAX + 4];
    for (int guard = 0; guard < 24; guard++) {
        int n = l->recv(kind, buf, sizeof buf);
        if (n == 0) break;
        if (kind == DUO_SURF && n >= (int)sizeof(DuoSurf)) {
            DuoSurf s; memcpy(&s, buf, sizeof s);
            if (s.world != g_ticket.worldKey) continue;                  // (they're on some other world)
            if (!d.here) {
                d.met = true; d.leader = -1;
                if (s.downFor < 2.f) d.arriveT = 1.6f;                  // their beam, coming down
                say(d, duoPeerName(), "IS DOWN HERE WITH YOU", 2.6f);
                hx::swell(0.4f, 0.2f, 0.5f);
                d.seenGesture = s.gesture;
            }
            d.them = s; d.here = true; d.heardMs = millis();
            // who dreams: one rule applied to the same two claims on both devices
            uint8_t mine = claimOf(d);
            int8_t want = d.leader;
            if (mine == DUOC_LEAD && s.claim != DUOC_LEAD) want = 1;
            else if (s.claim == DUOC_LEAD && mine != DUOC_LEAD) want = 0;
            else if (mine == s.claim) want = l->anchor() ? 1 : 0;        // both unsure, both leading, both following
            d.leader = want;
            if (s.gesture != d.seenGesture) {
                if (s.gestureKind == DUOG_COME) { d.comeT = 3.f; d.pulseT = 3.f; say(d, duoPeerName(), "IS CALLING YOU OVER", 2.6f); hx::pop(0.4f, 0.05f); hx::pop(0.3f, 0.05f); }
                else { d.waveT = 2.2f; d.pulseT = 1.5f; hx::pop(0.35f, 0.04f); }
                d.seenGesture = s.gesture;
            }
            if (d.giftPending && s.giftTaken == d.giftPending) {         // they took what I offered
                if (d.onGift) d.onGift(d.giftWhat, -1);
                char b[44]; snprintf(b, sizeof b, "%s TOOK THE %s", duoPeerName(), d.giftWhat ? "BUG" : "FISH");
                say(d, b, "IT RIDES HOME IN THEIR HOLD", 2.4f);
                d.giftPending = 0;
            }
        } else if (kind == DUO_SCAN && n >= (int)sizeof(DuoScanMsg)) {
            DuoScanMsg sc; memcpy(&sc, buf, sizeof sc); sc.name[19] = 0;
            add(d.theirScans, d.theirScanN, 24, sc.key);
            if (has(d.myScans, d.myScanN, sc.key) && !has(d.confirmed, d.confirmedN, sc.key)) confirm(d, sc.key, sc.name, true);
        } else if (kind == DUO_GIFT && n >= (int)sizeof(DuoGiftMsg)) {
            DuoGiftMsg g; memcpy(&g, buf, sizeof g);
            if (g.id == d.lastOffer) continue;                           // (it repeats until it's taken)
            d.lastOffer = g.id; d.offerId = g.id; d.offerWhat = g.what; d.offerT = 10.f;
            char b[44]; snprintf(b, sizeof b, "%s OFFERS A %s", duoPeerName(), g.what ? "BUG" : "FISH");
            say(d, b, "TAP THEM TO TAKE IT", 3.f); hx::pop(0.3f, 0.04f);
        } else if (kind >= DUO_WORLD && d.onWorld) d.onWorld(kind, buf, n);
    }
}

void duoStep(DuoSession& d, float dt, const DuoSurf& mine) {
    d.met = false;
    if (!d.on) return;
    if (!duoLink()) { d.here = false; return; }
    d.downT += dt;
    receive(d);
    if (d.here && millis() - d.heardMs > 2500) {                         // gone (up to their ship, or out of range)
        d.here = false; d.leader = -1;
        if (!(d.them.flags & (DUOF_LEAVING | DUOF_BEAMING))) say(d, duoPeerName(), "IS OUT OF RANGE", 2.f);
    }
    for (float* t : {&d.waveT, &d.comeT, &d.pulseT, &d.arriveT, &d.offerT}) if (*t > 0.f) *t -= dt;
    d.surfT -= dt;
    if (d.surfT <= 0.f) {
        d.surfT = 0.1f;
        DuoSurf s = mine;
        s.world = g_ticket.worldKey; s.downFor = d.downT;
        s.gesture = d.gesture; s.gestureKind = d.gestureKind; s.giftTaken = d.taken; s.claim = claimOf(d);
        send(DUO_SURF, &s, sizeof s);
    }
    if (d.giftPending) {                                                 // an offer: again until it's taken (or it lapses)
        d.giftT -= dt; d.giftSendT -= dt;
        if (d.giftT <= 0.f) { d.giftPending = 0; say(d, "THE OFFER LAPSED", "", 1.4f); }
        else if (d.giftSendT <= 0.f) { d.giftSendT = 0.5f; DuoGiftMsg g{d.giftPending, d.giftWhat, {0, 0}}; send(DUO_GIFT, &g, sizeof g); }
    }
}

float duoDistance(const DuoSession& d, float x, float y) { return hypotf(d.them.x - x, d.them.y - y); }
float duoClockError(const DuoSession& d, float myT) { return d.them.t + (millis() - d.heardMs) / 1000.f - myT; }

void duoWave(DuoSession& d) { d.gesture++; d.gestureKind = DUOG_WAVE; say(d, "YOU WAVE", "", 1.f); hx::tap(70, 20); }
void duoCallOver(DuoSession& d) {
    d.gesture++; d.gestureKind = DUOG_COME;
    char b[44]; snprintf(b, sizeof b, "YOU CALL %s OVER", duoPeerName()); say(d, b, "", 1.4f); hx::tap(90, 30);
}
bool duoOffer(DuoSession& d, uint8_t what) {
    d.giftWhat = what;
    d.giftPending = ++d.giftId ? d.giftId : ++d.giftId;
    d.giftT = 10.f; d.giftSendT = 0.f;
    char b[44]; snprintf(b, sizeof b, "YOU OFFER A %s", what ? "BUG" : "FISH");
    char c[44]; snprintf(c, sizeof c, "TO %s", duoPeerName());
    say(d, b, c, 2.f); hx::tap(60, 20);
    return true;
}
void duoTake(DuoSession& d) {
    if (d.offerT <= 0.f) return;
    if (d.onGift) d.onGift(d.offerWhat, +1);
    d.taken = d.offerId; d.offerT = 0.f;
    say(d, d.offerWhat ? "TOOK THE BUG" : "TOOK THE FISH", "IT RIDES HOME IN YOUR HOLD", 2.2f); hx::tap(80, 25);
}
void duoScanned(DuoSession& d, uint32_t key, const char* name) {
    if (!d.on || !duoLink()) return;
    add(d.myScans, d.myScanN, 24, key);
    DuoScanMsg sc{}; sc.key = key; snprintf(sc.name, sizeof sc.name, "%s", name);
    if (has(d.theirScans, d.theirScanN, key) && !has(d.confirmed, d.confirmedN, key)) { confirm(d, key, name, false); sc.confirm = 1; }
    else logCredit(g_ticket.worldKey, key, name, duoMyName(), "");
    for (int i = 0; i < 3; i++) send(DUO_SCAN, &sc, sizeof sc);          // (thrice: it matters)
}

}  // namespace core
