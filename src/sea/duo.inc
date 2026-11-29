// ============================================================
//  The ocean duo (part of main.cpp, after visit.inc). Two pilots dropped into one ocean from a shared sky
//  (signals). The session (who leads, presence, gestures, confirmed scans, the clock) is the planet's too
//  (core/duo_session.h); this is how an ocean keeps two dreams as one:
//   - TOGETHER (the follower within ~12 m of the leader) the follower's device takes on the leader's dream: the
//     same seabed (dreamt from where the leader is, as far along as the leader is), the same kelp and stones, the
//     same creatures and schools, the same clock. Drift apart and each dreams on alone; swim back and they cohere.
//   - their sub: the sheet's five views (top, front, side, back, bottom: whichever faces you), lit by the water's
//     light, hidden behind whatever is nearer (the frame's depth buffer), only through the glass in the cockpit
//   - the compass (and the cockpit's sonar) shows where they are, so a lost pair can swim back together
//   - tap their sub: a wave. Tap the compass (or the sonar on the dash): "come over here"
//   - no trading down here: the sea keeps no specimens, only what the scanner read
// ============================================================
#include "../core/duo.h"
#include "../core/duo_session.h"
#include "../core/sub_art.h"
#include "../core/mem.h"

enum : uint8_t { SM_FIELD = core::DUO_WORLD, SM_CRIT, SM_SCHOOL, SM_ROUTE };
struct SeaObj { int16_t x, y, z; uint16_t a, b, top, radius; uint8_t type, var; uint32_t seed; uint8_t solid, pad[3]; };   // cm around the leader; z dm
struct SeaField { float px, py; uint16_t first; uint8_t n, pad; SeaObj o[9]; };
struct SeaCrit { uint8_t first, n, pad[2]; sea::Critter c[3]; };
struct SeaSchool { uint8_t on, kind, n, bait; float x, y, z, vx, vy, vz, tx, ty, tz, spread, t0; uint32_t seed; };
struct SeaSchools { SeaSchool s[sea::SCHOOL_N]; };
struct SeaRoute { int16_t cur, base; uint8_t n, pad[3]; uint8_t biome[24]; };
static_assert(sizeof(SeaField) <= core::DUO_MAX && sizeof(SeaCrit) <= core::DUO_MAX && sizeof(SeaSchools) <= core::DUO_MAX, "duo messages fit the radio");

static const float SD_JOIN = 12.f, SD_PART = 18.f;     // metres: dreams cohere inside JOIN, part beyond PART
static const float SD_GHOST = 16.f, SD_GONE = 40.f;    // their sub: solid inside GHOST, a flicker out to GONE
static const float SUB_ART_M = 0.07f;                  // metres per art pixel (the side view: 100 px, a 7 m hull)
static struct SeaDuo {
    core::DuoSession s;
    bool placed, together, live;
    float wantT, fieldT, critT, schoolT, routeT, shimmerT;
    uint16_t fieldNext;
    uint8_t critNext;
    uint8_t have[(sea::FIELD_N + 7) / 8];
    int haveN;
    int boxX0, boxY0, boxX1, boxY1;   // where their sub was drawn (panel px), for taps
    int view;                          // the view decoded into the scratch (-1 none)
    // where their sub is, as you see it: their reports come ten times a second, so between them it swims on
    // (dead reckoning from their heading and speed) and eases onto each new report rather than hopping to it
    bool pOk; float px, py, pz, pyaw, ppitch;
    float lean, prevYaw;               // front / back views: leaning into their turns (from how fast their heading turns)
} s_sd;
#define S s_sd.s

static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static uint8_t* s_subPx = nullptr;     // one decoded view (the world's scratch)
static const int BUB_N = 28;
static float s_bub[BUB_N * 4];         // their bubbles: x, y, z, age (see sea::MateView)
static int s_bubNext = 0; static float s_bubAcc = 0.f; static uint32_t s_bubRnd = 1;
static float bubRand() { s_bubRnd = s_bubRnd * 1664525u + 1013904223u; return (s_bubRnd >> 8) * (1.f / 16777216.f); }
static void bubStep(float dt) {   // off the props, more the faster they go; they rise, wobble and spread
    for (int i = 0; i < BUB_N; i++) {
        float* b = s_bub + i * 4;
        if (b[3] > sea::MATE_BUB_LIFE) continue;
        b[3] += dt;
        float w = sinf(b[3] * 7.f + i * 1.9f) * 0.35f;
        b[0] += w * dt; b[1] += cosf(b[3] * 6.f + i) * 0.3f * dt; b[2] += (0.6f + (i % 5) * 0.12f) * dt;
    }
    if (!S.here) return;
    s_bubAcc += dt * (2.5f + 9.f * fminf(1.f, S.them.speed / 4.f));
    float cy = cosf(s_sd.pyaw), sy = sinf(s_sd.pyaw), cp = cosf(s_sd.ppitch), sp = sinf(s_sd.ppitch);
    while (s_bubAcc >= 1.f) {
        s_bubAcc -= 1.f;
        float* b = s_bub + s_bubNext * 4; s_bubNext = (s_bubNext + 1) % BUB_N;
        float side = (bubRand() < 0.5f ? -1.f : 1.f) * (0.9f + bubRand() * 0.4f);   // (the twin props)
        float back = 3.6f + bubRand() * 0.8f;
        b[0] = s_sd.px - cy * cp * back - sy * side; b[1] = s_sd.py - sy * cp * back + cy * side;
        b[2] = s_sd.pz - sp * back + (bubRand() - 0.5f) * 0.6f; b[3] = bubRand() * 0.2f;
    }
}
static float duoDist() { return hypotf(s_sd.px - subX, s_sd.py - subY); }   // (to their sub as seen: see duoStep)
static void duoToast(const char* a, const char* b, float sec) { seaToast(a, b, sec); }
static bool duoMirroring() { return S.on && s_sd.together; }

// ---- the leader: what my dream is made of ----
static void duoSendField(int count) {
    const sea::FieldObj* objs = sea::fieldObjects();
    for (int k = 0; k < count; k++) {
        SeaField f; f.px = subX; f.py = subY; f.first = s_sd.fieldNext; f.n = 0; f.pad = 0;
        for (int i = 0; i < 9 && s_sd.fieldNext + i < sea::FIELD_N; i++) {
            const sea::FieldObj& o = objs[s_sd.fieldNext + i]; SeaObj& d = f.o[i];
            d.x = (int16_t)lroundf((o.x - subX) * 100.f); d.y = (int16_t)lroundf((o.y - subY) * 100.f);
            d.z = (int16_t)lroundf(fmaxf(o.z * 10.f, -32000.f));
            d.a = (uint16_t)lroundf(fminf(o.a * 100.f, 65535.f)); d.b = (uint16_t)lroundf(fminf(o.b * 100.f, 65535.f));
            d.top = (uint16_t)lroundf(fminf(fmaxf(o.top, 0.f) * 100.f, 65535.f)); d.radius = (uint16_t)lroundf(fminf(o.radius * 100.f, 65535.f));
            d.type = o.type; d.var = o.var; d.seed = o.seed; d.solid = o.solid; d.pad[0] = d.pad[1] = d.pad[2] = 0;
            f.n++;
        }
        core::duoSendWorld(SM_FIELD, &f, (int)(offsetof(SeaField, o) + f.n * sizeof(SeaObj)));
        s_sd.fieldNext = (uint16_t)(s_sd.fieldNext + f.n >= sea::FIELD_N ? 0 : s_sd.fieldNext + f.n);
    }
}
static void duoSendCritters() {
    const sea::Critter* cr = sea::fieldCritters();
    SeaCrit c; c.first = s_sd.critNext; c.n = 3; c.pad[0] = c.pad[1] = 0;
    for (int i = 0; i < 3; i++) c.c[i] = cr[(c.first + i) % sea::CRIT_N];
    core::duoSendWorld(SM_CRIT, &c, sizeof c);
    s_sd.critNext = (uint8_t)((s_sd.critNext + 3) % sea::CRIT_N);
}
static void duoSendSchools() {
    const sea::School* sc = sea::fieldSchools();
    SeaSchools m;
    for (int i = 0; i < sea::SCHOOL_N; i++) {
        const sea::School& s = sc[i]; SeaSchool& d = m.s[i];
        d.on = s.on; d.kind = s.kind; d.n = s.n; d.bait = s.bait;
        d.x = s.x; d.y = s.y; d.z = s.z; d.vx = s.vx; d.vy = s.vy; d.vz = s.vz; d.tx = s.tx; d.ty = s.ty; d.tz = s.tz;
        d.spread = s.spread; d.t0 = s.t0; d.seed = s.seed;
    }
    core::duoSendWorld(SM_SCHOOL, &m, sizeof m);
}
static void duoSendRoute() {
    SeaRoute r{}; int cur;
    r.base = (int16_t)sea::journeyExport(cur, r.biome, 24); r.cur = (int16_t)cur; r.n = 24;
    core::duoSendWorld(SM_ROUTE, &r, sizeof r);
}

// ---- the follower: taking the leader's dream on (all of it in world coordinates: straight in) ----
static void duoOnWorld(uint8_t kind, const uint8_t* buf, int n) {
    if (S.leader != 0 || !s_sd.together) return;
    if (kind == SM_FIELD && n >= (int)offsetof(SeaField, o)) {
        SeaField f; memcpy(&f, buf, n < (int)sizeof f ? n : (int)sizeof f);
        sea::FieldObj* objs = sea::fieldObjectsRW();
        for (int i = 0; i < f.n && i < 9 && f.first + i < sea::FIELD_N; i++) {
            const SeaObj& d = f.o[i]; int s = f.first + i; sea::FieldObj& o = objs[s];
            o.x = f.px + d.x * 0.01f; o.y = f.py + d.y * 0.01f; o.z = d.z * 0.1f;
            o.a = d.a * 0.01f; o.b = d.b * 0.01f; o.top = d.top * 0.01f; o.radius = d.radius * 0.01f;
            o.seed = d.seed; o.type = d.type; o.var = d.var; o.solid = d.solid != 0;
            if (!(s_sd.have[s >> 3] & (1 << (s & 7)))) { s_sd.have[s >> 3] |= (uint8_t)(1 << (s & 7)); s_sd.haveN++; }
        }
    } else if (kind == SM_CRIT && n >= (int)sizeof(SeaCrit)) {
        SeaCrit c; memcpy(&c, buf, sizeof c);
        sea::Critter* cr = sea::fieldCrittersRW();
        for (int i = 0; i < c.n && i < 3; i++) {
            sea::Critter& k = cr[(c.first + i) % sea::CRIT_N];
            bool face = k.faceRight;                                     // (the renderer's, from how it crosses my view)
            k = c.c[i]; k.faceRight = face;
        }
    } else if (kind == SM_SCHOOL && n >= (int)sizeof(SeaSchools)) {
        SeaSchools m; memcpy(&m, buf, sizeof m);
        sea::School* sc = sea::fieldSchoolsRW();
        for (int i = 0; i < sea::SCHOOL_N; i++) {
            const SeaSchool& d = m.s[i]; sea::School& s = sc[i];
            bool fresh = d.on && (!s.on || s.seed != d.seed);
            s.on = d.on; s.kind = d.kind; s.n = d.n < sea::FISH_N ? d.n : sea::FISH_N; s.bait = d.bait;
            s.x = d.x; s.y = d.y; s.z = d.z; s.vx = d.vx; s.vy = d.vy; s.vz = d.vz; s.tx = d.tx; s.ty = d.ty; s.tz = d.tz;
            s.spread = d.spread; s.t0 = d.t0; s.seed = d.seed;
            if (fresh) for (int f = 0; f < s.n; f++) {                    // a school new to me: its fish around it (they settle in)
                uint32_t h = s.seed * 2654435761u + f * 0x9E37u;
                s.fx[f] = s.x + ((h & 255) / 255.f - 0.5f) * s.spread * 2.f; s.fy[f] = s.y + (((h >> 8) & 255) / 255.f - 0.5f) * s.spread * 2.f;
                s.fz[f] = s.z + (((h >> 16) & 255) / 255.f - 0.5f) * s.spread; s.fvx[f] = s.fvy[f] = 0.f;
            }
        }
    } else if (kind == SM_ROUTE && n >= (int)sizeof(SeaRoute)) {
        SeaRoute r; memcpy(&r, buf, sizeof r);
        sea::journeyMirror(r.cur, r.base, r.biome, r.n);
    }
}

static void duoPart() {
    s_sd.together = s_sd.live = false; s_sd.haveN = 0; memset(s_sd.have, 0, sizeof s_sd.have);
    sea::fieldMirror(false);
    sea::terrainDreamer(false, 0.f, 0.f, 0.f);
}
static void duoReset() {
    memset(&s_sd, 0, sizeof s_sd);
    for (int i = 0; i < BUB_N; i++) s_bub[i * 4 + 3] = 99.f;
    s_sd.view = -1; s_sd.boxX1 = -1;
    core::duoBegin(S, s_visit && core::g_ticket.duo, duoToast, duoOnWorld, nullptr);
    sea::fieldMirror(false);
    sea::terrainDreamer(false, 0.f, 0.f, 0.f);
    sea::cockpitMate(false, 0.f, 0.f);
}

// Every frame, after the sub has moved (before the journey, the seabed and the field catch up with it).
static void duoStep(float dt) {
    if (!S.on) return;
    core::DuoSurf me{};
    me.x = subX; me.y = subY; me.z = subZ; me.yaw = sea::helmYaw(); me.pitch = sea::helmPitch(); me.D = distanceTravelled;
    me.t = (millis() - s_t0) / 1000.f; me.speed = subSpeed;
    me.flags = (s_recall != RC_NONE ? core::DUOF_BEAMING : 0) | (s_sd.together ? core::DUOF_FOLLOWING : 0)
             | (s_sd.together && !s_sd.live ? core::DUOF_WANT_FIELD : 0) | (lightsOn ? core::DUOF_LIGHTS : 0);
    bool wasHere = S.here;
    core::duoStep(S, dt, me);
    if (S.met) s_sd.placed = false;
    if (S.here) {                                                           // their sub, as seen: reckoned on and eased in
        float age = fminf((millis() - S.heardMs) / 1000.f, 0.5f);
        float cy = cosf(S.them.yaw), sy = sinf(S.them.yaw), cp = cosf(S.them.pitch), sp = sinf(S.them.pitch);
        float tx = S.them.x + cy * cp * S.them.speed * age, ty = S.them.y + sy * cp * S.them.speed * age, tz = S.them.z + sp * S.them.speed * age;
        float ex = tx - s_sd.px, ey = ty - s_sd.py, ez = tz - s_sd.pz;
        if (!s_sd.pOk || ex * ex + ey * ey + ez * ez > 64.f) {
            s_sd.px = tx; s_sd.py = ty; s_sd.pz = tz; s_sd.pyaw = s_sd.prevYaw = S.them.yaw; s_sd.ppitch = S.them.pitch; s_sd.pOk = true;
        } else {
            float k = 1.f - expf(-dt * 6.f);
            s_sd.px += ex * k; s_sd.py += ey * k; s_sd.pz += ez * k;
            s_sd.pyaw = core::wrapPi(s_sd.pyaw + core::wrapPi(S.them.yaw - s_sd.pyaw) * k);
            s_sd.ppitch += (S.them.pitch - s_sd.ppitch) * k;
        }
        float rate = core::wrapPi(s_sd.pyaw - s_sd.prevYaw) / fmaxf(dt, 0.001f);
        s_sd.prevYaw = s_sd.pyaw;
        s_sd.lean += (fmaxf(-0.18f, fminf(0.18f, rate * 0.3f)) - s_sd.lean) * (1.f - expf(-dt * 3.f));
    } else s_sd.pOk = false;
    bubStep(dt);
    if ((wasHere && !S.here) || (S.leader != 0 && s_sd.together)) duoPart();
    if (s_sd.shimmerT > 0.f) s_sd.shimmerT -= dt;
    if (S.here && S.leader == 0) {
        float age = (millis() - S.heardMs) / 1000.f;
        if (!s_sd.placed && S.downT < 6.f) {                                     // just dropped in beside them
            float rx = -sinf(S.them.yaw), ry = cosf(S.them.yaw);
            subX = S.them.x + rx * 8.f; subY = S.them.y + ry * 8.f; subZ = S.them.z;   // (a hull's length off their beam)
            distanceTravelled = S.them.D;
            sea::helmSetAttitude(S.them.yaw, 0.f);
            sea::terrainDreamer(true, S.them.x, S.them.y, S.them.D);
            sea::terrainInit(subX, subY, distanceTravelled);
            subZ = fmaxf(subZ, sea::terrainFloor(subX, subY) + 1.6f);
            s_sd.together = true; s_sd.live = false; s_sd.wantT = 0.f;
            sea::fieldMirror(true);
        }
        s_sd.placed = true;
        float d = duoDist();
        bool leaving = (S.them.flags & (core::DUOF_LEAVING | core::DUOF_BEAMING)) != 0;
        if (!s_sd.together && d < SD_JOIN && !leaving) {
            s_sd.together = true; s_sd.live = false; s_sd.wantT = 0.f;
            sea::fieldMirror(true);
            sea::terrainDreamer(true, S.them.x, S.them.y, S.them.D);
        }
        if (s_sd.together && (d > SD_PART || leaving)) {
            duoPart();
            seaToast("YOUR DREAMS DRIFT APART", "FOLLOW THE COMPASS BACK", 2.2f);
        }
        if (s_sd.together) {
            sea::terrainDreamer(true, S.them.x, S.them.y, S.them.D);               // the seabed ahead: as they dream it
            distanceTravelled = S.them.D + S.them.speed * fminf(age, 0.3f);     // as far along: the same biomes
            if (!s_sd.live) {
                s_sd.wantT += dt;
                if (s_sd.haveN >= sea::FIELD_N - 4 || (s_sd.wantT > 2.5f && s_sd.haveN > sea::FIELD_N / 2)) {
                    s_sd.live = true; s_sd.shimmerT = 0.6f;
                    sea::terrainInit(subX, subY, distanceTravelled);           // the seabed around me, re-dreamt as theirs
                    if (S.downT > 4.f) seaToast("YOUR DREAMS COHERE", "", 1.6f);
                    hx::swell(0.35f, 0.15f, 0.5f);
                }
            }
        }
        float err = core::duoClockError(S, (millis() - s_t0) / 1000.f);      // their clock is the sea's clock
        if (fabsf(err) > 5.f) s_t0 -= (int32_t)(err * 1000.f);
        else if (fabsf(err) > 0.03f) s_t0 -= (int32_t)(err * 200.f);
    }
    if (S.here) {                                                           // two hulls don't pass through each other: ease apart
        float ax = subX - s_sd.px, ay = subY - s_sd.py, az = subZ - s_sd.pz, l = sqrtf(ax * ax + ay * ay + az * az);
        const float HULLS = 3.4f;
        if (l < HULLS) {
            if (l < 0.05f) { ax = -sinf(s_sd.pyaw); ay = cosf(s_sd.pyaw); az = 0.f; l = 1.f; }
            float k = fminf(HULLS - l, 2.f * dt * (1.f + (HULLS - l))) / l, bump;
            sea::fieldMove(subX, subY, subZ, ax * k, ay * k, az * k * 0.5f, &bump);
            if (subSpeed > 0.f && ax * cosf(sea::helmYaw()) + ay * sinf(sea::helmYaw()) < 0.f) subSpeed *= 1.f - fminf(1.f, dt * 3.f);   // (nosing into them: slowed)
        }
    }
    if (S.here && S.leader == 1 && (S.them.flags & core::DUOF_FOLLOWING)) {   // I lead: what my dream's made of
        if (S.them.flags & core::DUOF_WANT_FIELD) duoSendField(2);
        else { s_sd.fieldT -= dt; if (s_sd.fieldT <= 0.f) { s_sd.fieldT = 0.1f; duoSendField(1); } }
        s_sd.critT -= dt;   if (s_sd.critT <= 0.f)   { s_sd.critT = 0.1f; duoSendCritters(); }   // (6 creatures, 3 a packet: each 5x a second; they swim on between)
        s_sd.schoolT -= dt; if (s_sd.schoolT <= 0.f) { s_sd.schoolT = 0.25f; duoSendSchools(); }
        s_sd.routeT -= dt;  if (s_sd.routeT <= 0.f)  { s_sd.routeT = 1.f; duoSendRoute(); }
    }
}

// Before the frame: the compass and the sonar learn where they are.
static void duoHud() {
    bool fr = S.on && S.here;
    sea::g_hud.mate = fr;
    sea::g_hud.mateBearing = fr ? atan2f(s_sd.py - subY, s_sd.px - subX) : 0.f;
    sea::g_hud.mateDist = fr ? duoDist() : 0.f;
    sea::g_hud.matePulse = S.pulseT;
    sea::cockpitMate(fr, s_sd.px, s_sd.py);
    sea::MateView mv{fr, fr && (S.them.flags & core::DUOF_LIGHTS) != 0, s_sd.px, s_sd.py, s_sd.pz, s_sd.pyaw, s_sd.ppitch, s_bub, S.on ? BUB_N : 0};
    sea::renderSetMate(mv);
}

// ---- their sub, on the overlay ----
static inline void sdPx(uint16_t* o, int x, int y, uint16_t c) { if ((unsigned)x < 320u && (unsigned)y < 240u) o[y * 320 + x] = c ? c : 0x0821; }
static void sdRect(uint16_t* o, int x, int y, int w, int h, uint16_t c) {
    for (int yy = y; yy < y + h; yy++) for (int xx = x; xx < x + w; xx++) sdPx(o, xx, yy, c);
    sea::cockpitMark(x, y, x + w, y + h);
}
// where the canopy is in each view's art (its middle and radius, art pixels)
static bool sdCanopyAt(int view, int& ax, int& ay, int& r) {
    if (view == core::SUB_SIDE) { ax = 90; ay = 46; r = 14; return true; }
    if (view == core::SUB_FRONT) { ax = 32; ay = 36; r = 16; return true; }
    if (view == core::SUB_TOP) { ax = 92; ay = 34; r = 18; return true; }
    if (view == core::SUB_BOTTOM) { ax = 30; ay = 7; r = 12; return true; }
    return false;
}
static void sdDecode(int view) {
    if (s_sd.view == view) return;
    if (!s_subPx) core::worldArray(s_subPx, 100 * 80, false);
    if (!s_subPx) return;
    const core::SubFrame& f = core::SUB_FRAMES[view];
    const uint8_t* p = core::SUB_RLE + f.at;
    for (int y = 0; y < f.h; y++) {
        uint8_t* row = s_subPx + y * f.w;
        for (int x = 0; x < f.w;) {
            uint8_t b = *p++;
            if (b & 0x80) { int n = (b & 0x7F) + 1; memset(row + x, 0, n); x += n; }
            else { int n = b + 1; memcpy(row + x, p, n); p += n; x += n; }
        }
    }
    // the lamps (the two floods on top and the periscope lens): marked with the top bit, to blaze when they're on
    struct R { uint8_t view, x0, y0, x1, y1; };
    static const R LAMPS[] = {{core::SUB_SIDE, 58, 24, 63, 24}, {core::SUB_SIDE, 73, 25, 77, 27}, {core::SUB_SIDE, 59, 11, 60, 14},
                              {core::SUB_FRONT, 30, 6, 33, 8}, {core::SUB_FRONT, 35, 14, 36, 14},
                              {core::SUB_TOP, 56, 29, 62, 36}, {core::SUB_TOP, 74, 29, 80, 36}};   // (top: the pale pixels in these)
    for (const R& r : LAMPS) if (r.view == view)
        for (int y = r.y0; y <= r.y1; y++) for (int x = r.x0; x <= r.x1; x++) {
            uint8_t& v = s_subPx[y * f.w + x];
            if (!v) continue;
            if (view == core::SUB_TOP) {
                uint16_t c = core::SUB_PAL[v - 1];
                if (((c >> 11) << 3) + (((c >> 5) & 63) << 2) + ((c & 31) << 3) < 520) continue;
            }
            v |= 0x80;
        }
    // the canopy's glass (always lit from inside, like the lime lights): the pale pixels of the dome, bit 0x40
    int ccx, ccy, ccr;
    if (sdCanopyAt(view, ccx, ccy, ccr))
        for (int y = 0; y < f.h; y++) for (int x = 0; x < f.w; x++) {
            uint8_t& v = s_subPx[y * f.w + x];
            if (!v || (v & 0x80) || (x - ccx) * (x - ccx) + (y - ccy) * (y - ccy) > ccr * ccr) continue;
            uint16_t c = core::SUB_PAL[(v & 0x3F) - 1];
            int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
            if (r + g + b > 420 && b >= r) v |= 0x40;
        }
    s_sd.view = view;
}
// where the lamps sit in each view's art (their middle)
static bool sdLampAt(int view, int& ax, int& ay) {
    if (view == core::SUB_SIDE) { ax = 67; ay = 21; return true; }
    if (view == core::SUB_FRONT) { ax = 32; ay = 9; return true; }
    if (view == core::SUB_TOP) { ax = 68; ay = 33; return true; }
    return false;
}
// their beam: the plum column from the surface down to them (arriving, or going back up)
static void sdBeam(uint16_t* o, int cx, int bot, float w, float t) {
    const core::BeamLook& L = core::beamLook(true);
    int wO = (int)(4 + 14 * w), wI = (int)(2 + 6 * w);
    if (bot > 240) bot = 240;
    sea::cockpitMark(cx - wO - 2, 0, cx + wO + 2, bot);
    for (int y = 0; y < bot; y++) {
        float wob = 1.f + 0.15f * sinf(y * 0.09f + t * 9.f);
        int a = (int)(wO * wob), b = (int)(wI * wob);
        for (int x = -a; x <= a; x++) {
            int X = cx + x; if ((unsigned)X >= 320u || o[y * 320 + X]) continue;   // (only through the glass, in the cockpit)
            int ax = abs(x);
            if (ax <= b / 2) sdPx(o, X, y, L.inner);
            else if (ax <= b) sdPx(o, X, y, L.mid);
            else if (((X + y) & 1) == 0) sdPx(o, X, y, L.outer);
        }
    }
    for (int k = 0; k < 16; k++) {
        float u = fmodf(t * 0.8f + k * 0.0625f, 1.f);
        int y = (int)(bot - u * bot), x = cx + (int)(sinf(k * 2.7f + t * 4.f + u * 6.f) * wO * 1.2f);
        if ((unsigned)x < 320u && (unsigned)y < 240u && !o[y * 320 + x]) sdPx(o, x, y, L.spark[k % 3]);
    }
}
// their bubbles, off the props: in front of their hull when nearer than it, behind it (round it) when further
static void sdBubbles(uint16_t* o, float hullD) {
    float fpx = 160.f / tanf(sea::renderFov() * 0.5f);                  // panel pixels per metre at 1 m
    float lt = 0.45f + 0.55f * sea::g_scene.light;
    uint16_t ring = core::rgb565((int)(150 * lt), (int)(215 * lt), (int)(225 * lt)), hi = core::rgb565((int)(235 * lt), (int)(255 * lt), (int)(255 * lt));
    for (int i = 0; i < BUB_N; i++) {
        const float* b = s_bub + i * 4;
        if (b[3] < 0.f || b[3] > sea::MATE_BUB_LIFE) continue;
        int px, py; float d;
        if (!sea::renderProject(b[0], b[1], b[2], px, py, d) || d > 30.f) continue;
        if ((unsigned)px >= 320u || (unsigned)py >= 240u || !sea::renderDepthClear(px, py, d)) continue;
        if (b[3] > sea::MATE_BUB_LIFE * 0.7f && core::BAYER[(py & 3) * 4 + (px & 3)] < (int)((b[3] - sea::MATE_BUB_LIFE * 0.7f) / (sea::MATE_BUB_LIFE * 0.3f) * 16.f)) continue;
        bool front = d < hullD && !sea::cockpitOn();                    // (in the cockpit the struts could be in that box too)
        int r = (int)((0.05f + 0.045f * b[3]) * fpx / d + 0.5f);
        auto put = [&](int x, int y, uint16_t c) {
            if ((unsigned)x >= 320u || (unsigned)y >= 240u) return;
            uint16_t& q = o[y * 320 + x];
            if (q && !(front && s_sd.boxX1 > s_sd.boxX0 && x >= s_sd.boxX0 && x < s_sd.boxX1 && y >= s_sd.boxY0 && y < s_sd.boxY1)) return;   // (glass / messages: never; their hull: when nearer)
            q = c;
        };
        if (r < 1) { put(px, py, hi); }
        else {
            static const int8_t RC[12] = {64, 55, 32, 0, -32, -55, -64, -55, -32, 0, 32, 55};   // (cos, 64ths; sin is the same, a quarter on)
            for (int k = 0; k < 12; k++) put(px + ((RC[k] * r + 32) >> 6), py + ((RC[(k + 9) % 12] * r + 32) >> 6), ring);
            put(px - (r + 1) / 2, py - (r + 1) / 2, hi);
        }
        sea::cockpitMark(px - r - 1, py - r - 1, px + r + 1, py + r + 1);
    }
}
static void duoOverlay(uint16_t* o) {
    s_sd.boxX1 = -1;
    if (!o || !S.on || !S.here) return;
    float d = sqrtf((s_sd.px - subX) * (s_sd.px - subX) + (s_sd.py - subY) * (s_sd.py - subY) + (s_sd.pz - subZ) * (s_sd.pz - subZ));
    float myYaw = sea::helmYaw();
    int px, py; float pd;
    bool seen = d < SD_GONE && sea::renderProject(s_sd.px, s_sd.py, s_sd.pz, px, py, pd);
    if (seen) {
        // how big: a metre to my right of them, on the screen
        float mrx = -sinf(myYaw), mry = cosf(myYaw);
        int qx, qy; float qd;
        float ppm = sea::renderProject(s_sd.px + mrx, s_sd.py + mry, s_sd.pz, qx, qy, qd) ? hypotf((float)(qx - px), (float)(qy - py)) : 0.f;
        float k = ppm * SUB_ART_M;                                          // panel pixels per art pixel
        if (k > 3.2f) k = 3.2f;
        // which side of them faces me
        float cy = cosf(s_sd.pyaw), sy = sinf(s_sd.pyaw), cp = cosf(s_sd.ppitch), sp = sinf(s_sd.ppitch);
        float wx = subX - s_sd.px, wy = subY - s_sd.py, wz = subZ - s_sd.pz, wl = fmaxf(0.01f, d);
        float wf = (wx * cy * cp + wy * sy * cp + wz * sp) / wl, wr = (wx * -sy + wy * cy) / wl, wu = (wx * -cy * sp + wy * -sy * sp + wz * cp) / wl;
        int view; bool flip = false;
        if (fabsf(wu) > 0.75f) view = wu > 0.f ? core::SUB_TOP : core::SUB_BOTTOM;
        else if (fabsf(wf) > 1.3f * fabsf(wr)) view = wf > 0.f ? core::SUB_FRONT : core::SUB_BACK;
        else view = core::SUB_SIDE;
        if (view == core::SUB_SIDE) flip = (cy * mrx + sy * mry) < 0.f;      // (the side art's nose points right)
        sdDecode(view);
        const core::SubFrame& fr = core::SUB_FRAMES[view];
        // Each view turns in its own plane, smoothly: the side view with their pitch, the top and bottom views with
        // their heading (both: the way their nose points on your screen), the front and back views leaning into
        // their turns. The art is looked up through the turn (nearest pixel), and every point on it (the lamps,
        // the canopy) turns with it.
        float rot = 0.f;
        {
            float fr_ = cy * mrx + sy * mry, ff_ = cy * cosf(myYaw) + sy * sinf(myYaw);   // their heading, across and along my view
            if (view == core::SUB_FRONT) rot = -s_sd.lean;
            else if (view == core::SUB_BACK) rot = s_sd.lean;
            else if (view == core::SUB_SIDE) rot = (flip ? 1.f : -1.f) * s_sd.ppitch;                 // (nose up: up the screen)
            else if (view == core::SUB_TOP) rot = atan2f(-ff_, fr_);             // (from above, the far side is up the screen)
            else rot = core::wrapPi(atan2f(ff_, fr_) + 1.5707963f);             // (from below, the far side is down it; the art's nose up)
        }
        const float rc = cosf(rot), rs = sinf(rot);
        auto toScr = [&](float ax, float ay, float& X, float& Y) {              // a point on the art -> the panel
            float u = ((flip ? fr.w - 1 - ax : ax) + 0.5f - fr.w * 0.5f) * k, v = (ay + 0.5f - fr.h * 0.5f) * k;
            X = px + rc * u - rs * v; Y = py + rs * u + rc * v;
        };
        int R2 = (int)(0.5f * k * sqrtf((float)(fr.w * fr.w + fr.h * fr.h))) + 1;   // (the turned art's reach from its middle)
        int w2 = 2 * R2, h2 = 2 * R2;
        if (s_subPx && s_sd.view == view && fr.w * k >= 3.f && fr.h * k >= 2.f) {
            int x0 = px - R2, y0 = py - R2;
            // the water's light on them (and mine, when my floodlights are on and they're in reach of them)
            float lt = 0.35f + 0.65f * sea::g_scene.light;
            if (lightsOn) lt = fmaxf(lt, 0.85f - d * 0.025f);
            // the bright lime accents (hubs, running lights) glow on their own: never darkened
            // pal: in the water's light; lit: in their own floodlights' spill, around the lamps at the nose
            // ...and the water between: further off, they take on its haze, as everything else down here does
            // (the scene's own fog curve and colour; lights and glows keep a little more of themselves)
            float fr_, fg_, fb_, fog = sea::renderFogAt(d, fr_, fg_, fb_);
            auto haze = [&](int r, int g, int b, float k2) -> uint16_t {
                float f2 = fminf(1.f, fog * k2);
                return core::rgb565((int)(r + (fr_ - r) * f2), (int)(g + (fg_ - g) * f2), (int)(b + (fb_ - b) * f2));
            };
            uint16_t pal[33], lit[33], cpal[33]; pal[0] = lit[0] = cpal[0] = 0;
            for (int i = 0; i < 32; i++) {
                uint16_t c = core::SUB_PAL[i];
                int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
                bool glow = g > 190 && g > r * 1.5f && g > b * 1.6f;
                pal[i + 1] = glow ? haze(r, g, b, 0.6f) : haze((int)(r * lt), (int)(g * lt), (int)(b * lt), 1.f);
                lit[i + 1] = glow ? haze(r, g, b, 0.6f) : haze(imin(255, (int)(r * 1.05f + 18)), imin(255, (int)(g * 1.02f + 16)), imin(255, (int)(b * 0.95f + 8)), 0.85f);
                cpal[i + 1] = haze(r, g, b, 0.6f);
            }
            bool lamps = (S.them.flags & core::DUOF_LIGHTS) != 0;
            const uint16_t BLAZE = haze(255, 252, 236, 0.5f);
            int lampX = -9999, lampY = 0, lax, lay; float lampR2 = 0.f;
            if (lamps && sdLampAt(view, lax, lay)) {                            // where the lamps are, on the screen: their spill
                float lxf, lyf; toScr((float)lax, (float)lay, lxf, lyf); lampX = (int)lxf; lampY = (int)lyf;
                float rr = 1.9f * ppm; lampR2 = rr * rr;
            }
            // coherence: solid near, a dream-flicker further out
            float alpha = d < SD_GHOST ? 1.f : 1.f - (d - SD_GHOST) / (SD_GONE - SD_GHOST) * 0.85f;
            if (S.arriveT > 0.f) alpha *= 1.f - S.arriveT / 1.6f;
            if (S.them.flags & core::DUOF_BEAMING) alpha *= 0.35f;
            alpha *= 1.f - fminf(1.f, fmaxf(0.f, (fog - 0.6f) / 0.33f));          // (lost in the murk, as the creatures are)
            int lvl = (int)(alpha * 16.f), flick = (int)(millis() / 90) & 3;
            bool any = false;
            const uint8_t* zbuf = sea::renderDepth();
            const uint8_t zc = sea::renderDepthCode(pd);                         // (their depth, once: compared byte by byte)
            auto shade = [&](uint8_t raw, int ox, int oy) -> uint16_t {          // a pixel of their hull: lit, a lamp, the canopy
                uint8_t v = raw & 0x3F;
                if ((raw & 0x80) && lamps) return BLAZE;                         // a lamp, blazing
                if (raw & 0x40) return cpal[v];                                  // the canopy: lit from inside, always
                if (lampR2 > 0.f) {                                              // the spill round the lamps
                    float dx = (float)(ox - lampX), dy = (float)(oy - lampY), q = (dx * dx + dy * dy) / lampR2;
                    if (q < 1.f && core::BAYER[(oy & 3) * 4 + (ox & 3)] < (int)((1.f - q) * 22.f)) return lit[v > 32 ? 32 : v];
                }
                return pal[v > 32 ? 32 : v];
            };
            // from the panel back onto the art: u, v about the middle, turned back, in art pixels
            const float ik = 1.f / k;
            auto artAt = [&](float X, float Y, int& sx, int& sy2) -> bool {
                float u = X - px, v = Y - py;
                float ax = (rc * u + rs * v) * ik + fr.w * 0.5f, ay = (-rs * u + rc * v) * ik + fr.h * 0.5f;
                if (ax < 0.f || ay < 0.f) return false;
                sx = (int)ax; sy2 = (int)ay;
                return sx < fr.w && sy2 < fr.h;
            };
            if (k >= 2.f) {
                // drawn 2x or bigger: one art sample, one depth test, one colour per frame pixel (2x2 on the panel)
                int fx0 = imax(0, x0 >> 1), fx1 = imin(159, (x0 + w2 - 1) >> 1), fy0 = imax(0, y0 >> 1), fy1 = imin(119, (y0 + h2 - 1) >> 1);
                for (int fy = fy0; fy <= fy1; fy++)
                    for (int fx = fx0; fx <= fx1; fx++) {
                        int sx, sy2;
                        if (!artAt(fx * 2 + 1.f, fy * 2 + 1.f, sx, sy2)) continue;
                        uint8_t raw = s_subPx[sy2 * fr.w + (flip ? fr.w - 1 - sx : sx)];
                        if (!(raw & 0x3F)) continue;
                        if (zbuf && zbuf[fy * 160 + fx] < zc) continue;                 // the seabed, a rock, kelp: nearer
                        if (lvl < 16 && core::BAYER[((fy + flick) & 3) * 4 + ((fx + flick) & 3)] >= lvl) continue;
                        uint16_t c = shade(raw, fx * 2, fy * 2); if (!c) c = 0x0821;
                        uint16_t* q = o + fy * 2 * 320 + fx * 2;
                        if (!q[0]) q[0] = c; if (!q[1]) q[1] = c; if (!q[320]) q[320] = c; if (!q[321]) q[321] = c;   // (the canopy, a message: nearer)
                        any = true;
                    }
            } else {
                int ox0 = imax(0, x0), ox1 = imin(319, x0 + w2 - 1), oy0 = imax(0, y0), oy1 = imin(239, y0 + h2 - 1);
                for (int oy = oy0; oy <= oy1; oy++)
                    for (int ox = ox0; ox <= ox1; ox++) {
                        int sx, sy2;
                        if (!artAt(ox + 0.5f, oy + 0.5f, sx, sy2)) continue;
                        uint8_t raw = s_subPx[sy2 * fr.w + (flip ? fr.w - 1 - sx : sx)];
                        if (!(raw & 0x3F)) continue;
                        if (o[oy * 320 + ox]) continue;                                 // the canopy (or a message) is nearer
                        if (zbuf && zbuf[(oy >> 1) * 160 + (ox >> 1)] < zc) continue;   // the seabed, a rock, kelp: nearer
                        if (lvl < 16 && core::BAYER[((oy + flick) & 3) * 4 + ((ox + flick) & 3)] >= lvl) continue;
                        uint16_t c = shade(raw, ox, oy);
                        o[oy * 320 + ox] = c ? c : 0x0821;
                        any = true;
                    }
            }
            if (any) sea::cockpitMark(x0, y0, x0 + w2, y0 + h2);
            // Their lights. Each view has fixed points on its art: the lamps (the two floods on top and the periscope
            // lens: where hidden by the hull in that view, where they'd be), and the canopy. Beams go from each along
            // their heading as it falls on the screen (and a little down), widening and fading, shifting the water
            // behind toward the lamps' colour where nothing's nearer; the canopy's beam is weaker, wider, always on.
            // Visible lamps get a halo: a small bloom side-on, glare (capped) when their nose points at you.
            bool facing = wf > 0.5f;
            {
                enum : uint8_t { LAMP, HIDDEN, CANOPY };
                struct Src { float ax, ay; uint8_t kind; };
                static const Src SIDE[] = {{60.5f, 24.f, LAMP}, {75.f, 26.f, LAMP}, {59.5f, 12.5f, LAMP}, {92.f, 46.f, CANOPY}};
                static const Src FRONT[] = {{31.5f, 7.f, LAMP}, {35.5f, 14.f, LAMP}, {28.5f, 14.f, LAMP}, {32.f, 36.f, CANOPY}};
                static const Src TOP[] = {{59.f, 33.f, LAMP}, {77.f, 33.f, LAMP}, {50.f, 33.f, HIDDEN}, {92.f, 34.f, CANOPY}};
                static const Src BACK[] = {{32.f, 7.f, HIDDEN}, {29.f, 15.f, HIDDEN}, {35.f, 15.f, HIDDEN}};
                static const Src BOTTOM[] = {{27.f, 4.f, HIDDEN}, {30.f, 2.f, HIDDEN}, {33.f, 4.f, HIDDEN}, {30.f, 7.f, CANOPY}};
                const Src* src; int ns;
                switch (view) {
                    case core::SUB_SIDE: src = SIDE; ns = 4; break;
                    case core::SUB_FRONT: src = FRONT; ns = 4; break;
                    case core::SUB_TOP: src = TOP; ns = 4; break;
                    case core::SUB_BOTTOM: src = BOTTOM; ns = 4; break;
                    default: src = BACK; ns = 3; break;
                }
                float sx0[4], sy0[4]; bool on[4];
                int cax_, cay_, car_ = 0;                                        // the canopy's beam starts as wide as the canopy
                float cw0 = sdCanopyAt(view, cax_, cay_, car_) ? car_ * k * 0.85f : 3.f;
                for (int i = 0; i < ns; i++) {
                    toScr(src[i].ax, src[i].ay, sx0[i], sy0[i]);
                    on[i] = src[i].kind == CANOPY || lamps;
                }
                // the beams' direction on the screen: their heading (a little down), from a point 3 m ahead
                float bp = s_sd.ppitch - 0.2f, bcp = cosf(bp), cxf, cyf, exf, eyf;   // (their pitch as seen: eased, like their heading)
                if (sea::renderProjectF(s_sd.px, s_sd.py, s_sd.pz, cxf, cyf) &&
                    sea::renderProjectF(s_sd.px + cy * bcp * 3.f, s_sd.py + sy * bcp * 3.f, s_sd.pz + sinf(bp) * 3.f, exf, eyf)) {
                    float dxs = exf - cxf, dys = eyf - cyf, l3 = sqrtf(dxs * dxs + dys * dys), L = fminf(300.f, l3 * 4.5f);
                    if (L > 8.f) {
                        // In frame pixels (the beams' light is worked out once per 2x2), each beam a quad: its edges give
                        // each row's span, so only pixels inside a beam are looked at. The mask: the frame's own fine
                        // ordered dither, in panel pixels and pinned to the world (it turns with the view), so the beams
                        // sweep across a pattern that holds still.
                        float ux = dxs / l3, uy = dys / l3, sc = fmaxf(1.f, k * 0.5f), iL = 1.f / L;
                        // the side, top and bottom views: along the turned sprite's nose (and the side view's a little
                        // down), so hull and beams always agree; their length still from the projection (foreshortened)
                        float na = -99.f;
                        if (view == core::SUB_SIDE) na = flip ? 3.14159265f + rot - 0.2f : rot + 0.2f;
                        else if (view == core::SUB_TOP) na = rot;
                        else if (view == core::SUB_BOTTOM) na = rot - 1.5707963f;
                        if (na > -90.f) { ux = cosf(na); uy = sinf(na); }
                        float qx[4][4], qy[4][4], ha[4], hb[4], gn[4];
                        int ry0 = 120, ry1 = -1;
                        for (int i = 0; i < ns; i++) {
                            if (!on[i]) continue;
                            bool cn = src[i].kind == CANOPY;
                            ha[i] = cn ? cw0 : sc; hb[i] = cn ? 0.22f : 0.16f * sc; gn[i] = cn ? 0.35f : 0.9f;
                            float hs = ha[i], he = ha[i] + hb[i] * L, ex2 = sx0[i] + ux * L, ey2 = sy0[i] + uy * L;
                            float cx4[4] = {sx0[i] - uy * hs, ex2 - uy * he, ex2 + uy * he, sx0[i] + uy * hs};
                            float cy4[4] = {sy0[i] + ux * hs, ey2 + ux * he, ey2 - ux * he, sy0[i] - ux * hs};
                            for (int c = 0; c < 4; c++) { qx[i][c] = cx4[c] * 0.5f; qy[i][c] = cy4[c] * 0.5f; ry0 = imin(ry0, (int)floorf(qy[i][c])); ry1 = imax(ry1, (int)ceilf(qy[i][c])); }
                        }
                        ry0 = imax(ry0, 0); ry1 = imin(ry1, 119);
                        const uint8_t* fbp = core::frameBuffer(); const uint8_t* rgb = core::framePaletteRGB();
                        const uint8_t* zbuf = sea::renderDepth(); const uint8_t zcb = sea::renderDepthCode(fmaxf(0.5f, pd - 1.f));
                        float dark = (1.f - sea::g_scene.light * 0.5f) * (1.f - 0.8f * fog);   // (the haze swallows their beams too)
                        int dpan, dhor; sea::renderDitherOrigin(dpan, dhor);
                        int mx0 = 320, mx1 = -1, my0 = 240, my1 = -1;
                        for (int fy = ry0; fy <= ry1; fy++) {
                            float yc = fy + 0.5f; int lo[4], hi[4], rlo = 160, rhi = -1;
                            for (int i = 0; i < ns; i++) {
                                lo[i] = 1; hi[i] = 0;
                                if (!on[i]) continue;
                                float a = 1e9f, b = -1e9f;
                                for (int c = 0; c < 4; c++) {                                  // (this row across the quad's edges)
                                    int d2 = (c + 1) & 3; float ya = qy[i][c], yb = qy[i][d2];
                                    if ((yc < ya) == (yc < yb)) continue;
                                    float xx = qx[i][c] + (yc - ya) * (qx[i][d2] - qx[i][c]) / (yb - ya);
                                    a = fminf(a, xx); b = fmaxf(b, xx);
                                }
                                if (b < a) continue;
                                lo[i] = imax(0, (int)a); hi[i] = imin(159, (int)b);
                                rlo = imin(rlo, lo[i]); rhi = imax(rhi, hi[i]);
                            }
                            for (int fx = rlo; fx <= rhi; fx++) {
                                float X = fx * 2.f + 1.f, Y = fy * 2.f + 1.f, I = 0.f;
                                for (int i = 0; i < ns; i++) {
                                    if (fx < lo[i] || fx > hi[i]) continue;
                                    float vx = X - sx0[i], vy = Y - sy0[i], al = vx * ux + vy * uy;
                                    if (al <= 0.f || al >= L) continue;
                                    float hw = ha[i] + hb[i] * al, pp = fabsf(vy * ux - vx * uy);
                                    if (pp >= hw) continue;
                                    float e = 1.f - pp / hw;
                                    I += gn[i] * (1.f - al * iL) * e * (0.35f + 0.65f * e);
                                }
                                float lv = fminf(1.f, I * dark);
                                if (lv < 0.03f) continue;
                                if (zbuf && zbuf[fy * 160 + fx] < zcb) continue;               // (something nearer than the beam there)
                                int thr = (int)(lv * 19.2f - 0.5f);                            // (the dither: BAYER below this, lit)
                                float a = 0.4f + 0.3f * lv;
                                const uint8_t* c = rgb + fbp[fy * 160 + fx] * 3;
                                uint16_t bc = core::rgb565((int)(c[0] + (255 - c[0]) * a), (int)(c[1] + (244 - c[1]) * a), (int)(c[2] + (205 - c[2]) * a));
                                if (!bc) bc = 0x0821;
                                for (int sy3 = 0; sy3 < 2; sy3++) for (int sx3 = 0; sx3 < 2; sx3++) {
                                    int PX = fx * 2 + sx3, PY = fy * 2 + sy3;
                                    uint16_t& q = o[PY * 320 + PX];
                                    if (q || core::BAYER[((PY - 2 * dhor) & 3) * 4 + ((PX + 2 * dpan) & 3)] >= thr) continue;   // (their hull, the glass, a message)
                                    q = bc;
                                    mx0 = imin(mx0, PX); mx1 = imax(mx1, PX); my0 = imin(my0, PY); my1 = imax(my1, PY);
                                }
                            }
                        }
                        if (mx1 >= mx0) sea::cockpitMark(mx0, my0, mx1, my1);
                    }
                }
                if (lamps) {                                                     // the halos, on the lamps you can see
                    int r = facing ? imin(18, imax(3, (int)(0.5f * ppm))) : imin(7, imax(2, (int)(0.22f * ppm)));
                    float dens = (facing ? 14.f : 11.f) * (1.f - 0.7f * fog);
                    for (int i = 0; i < ns; i++) {
                        if (src[i].kind != LAMP) continue;
                        int hx = (int)sx0[i], hy = (int)sy0[i];
                        for (int yy = -r; yy <= r; yy++) for (int xx = -r; xx <= r; xx++) {
                            int X = hx + xx, Y = hy + yy; float q = (float)(xx * xx + yy * yy) / (float)(r * r);
                            if (q >= 1.f || (unsigned)X >= 320u || (unsigned)Y >= 240u) continue;
                            uint16_t& qq = o[Y * 320 + X];
                            bool hull = X >= x0 && X < x0 + w2 && Y >= y0 && Y < y0 + h2 && qq;
                            if (qq && !hull) continue;                            // (the glass or a message: never)
                            if (core::BAYER[(Y & 3) * 4 + (X & 3)] < (int)((1.f - q) * (1.f - q) * dens)) qq = BLAZE;
                        }
                        sea::cockpitMark(hx - r, hy - r, hx + r, hy + r);
                    }
                }
            }
            int cax, cay, car;
            if (facing && view == core::SUB_FRONT && sdCanopyAt(view, cax, cay, car)) {
                float ccxf, ccyf; toScr((float)cax, (float)cay, ccxf, ccyf);
                int ccx = (int)ccxf, ccy = (int)ccyf, cr = imin(40, imax(3, (int)(car * k * 1.25f)));
                for (int yy = -cr; yy <= cr; yy++) for (int xx = -cr; xx <= cr; xx++) {
                    int X = ccx + xx, Y = ccy + yy; float q = (float)(xx * xx + yy * yy) / (float)(cr * cr);
                    if (q >= 1.f || (unsigned)X >= 320u || (unsigned)Y >= 240u) continue;
                    uint16_t& qq = o[Y * 320 + X];
                    if (!(X >= x0 && X < x0 + w2 && Y >= y0 && Y < y0 + h2) && qq) continue;
                    if (core::BAYER[(Y & 3) * 4 + (X & 3)] < (int)((1.f - q) * 3.f)) qq = core::rgb565(220, 236, 230);
                }
                sea::cockpitMark(ccx - cr, ccy - cr, ccx + cr, ccy + cr);
            }
            s_sd.boxX0 = x0; s_sd.boxY0 = y0; s_sd.boxX1 = x0 + w2; s_sd.boxY1 = y0 + h2;
        }
        sdBubbles(o, pd);
        if (S.arriveT > 0.f || (S.them.flags & core::DUOF_BEAMING)) sdBeam(o, px, py, S.arriveT > 0.f ? S.arriveT / 1.6f : 1.f, S.downT);
        if (S.waveT > 0.f) {                                                 // a wave: a little bubble over them
            int tw = core::uiTextWidth("HI!", 1), bx = px - tw / 2, by = (s_sd.boxX1 > 0 ? s_sd.boxY0 : py) - 14;
            if (by < 26) by = 26;
            sdRect(o, bx - 3, by - 3, tw + 6, 14, core::rgb565(20, 26, 40));
            vText(o, bx, by, "HI!", core::rgb565(150, 235, 220), 1);
        }
    }
    if (s_sd.shimmerT > 0.f) vDissolve(s_sd.shimmerT / 0.6f * 0.5f, core::rgb565(200, 236, 240));   // the dreams cohering
    if (S.comeT > 0.f && !(seen && px >= 0 && px < 320 && py >= 0 && py < 240)) {   // "come over here": an arrow at the edge, their way
        float r = core::wrapPi(atan2f(s_sd.py - subY, s_sd.px - subX) - myYaw);
        int ax = r < 0 ? 18 : 302, ay = 110, dir = r < 0 ? -1 : 1;
        if (((int)(S.comeT * 6.f)) & 1) {
            for (int yy = -10; yy <= 10; yy++) for (int xx = 0; xx <= 10 - abs(yy); xx++) sdPx(o, ax + dir * xx, ay + yy, core::rgb565(200, 90, 200));
            sea::cockpitMark(ax - 12, ay - 11, ax + 12, ay + 11);
        }
    }
}

// ---- touch ----
static bool duoTap(int x, int y) {
    if (!S.on || !S.here || s_recall != RC_NONE) return false;
    if (s_sd.boxX1 > s_sd.boxX0 && x >= s_sd.boxX0 - 10 && x <= s_sd.boxX1 + 10 && y >= s_sd.boxY0 - 10 && y <= s_sd.boxY1 + 10) { core::duoWave(S); return true; }
    bool pit = sea::cockpitOn();
    if (pit ? (x >= 141 && x <= 178 && y >= 181 && y <= 213) : (y < 26 && x > 100 && x < 220)) { core::duoCallOver(S); return true; }   // the sonar / the compass
    return false;
}
static void duoScanned(uint32_t key, const char* name) { core::duoScanned(S, key, name); }
