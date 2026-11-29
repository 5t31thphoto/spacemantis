// ============================================================
//  The surface duo (part of main.cpp, after visit.inc). Two pilots came down to one world from a shared sky
//  (signals). The session itself (who leads, presence, gestures, confirmed scans, gifts, the clock) is shared
//  with the sea (core/duo_session.h); this is how a planet keeps two dreams as one:
//   - TOGETHER (the follower within ~10 m of the leader) the follower's device mirrors the leader's dream: the
//     same trees and stones, the same creatures, the same distance walked (so the same biomes), the same clock
//     and sky. Each still sees it from where they stand. Drift apart and each dreams on alone (the other fades
//     to a ghost, then only the compass knows where they are); walk back and the dreams cohere again.
//   - their card: the mantis astronaut, front / back / side, walking or standing, lit by the world's light and
//     hidden behind whatever is nearer (render.cpp's mask)
//   - tap their card: a wave. Tap the compass: "come over here". Hold their card: offer a specimen; tap their
//     card while they're offering: take it
// ============================================================
#include "partner_art.h"
#include "../core/duo.h"
#include "../core/duo_session.h"
#include "../core/mem.h"

enum : uint8_t { DM_FIELD = core::DUO_WORLD, DM_CRIT, DM_ROUTE };
struct DuoObj { int16_t x, y; uint16_t a, b; uint32_t seed; uint8_t type, var, flags, radius; };   // cm (around the leader), cm, 2 cm
struct DuoField { float px, py; uint16_t first; uint8_t n, pad; DuoObj o[14]; };
struct DuoCrit { float px, py; uint8_t first, n, pad[2]; mp::FieldCritter c[2]; };
struct DuoRoute { int16_t cur, base; uint8_t n, pad[3]; uint8_t biome[24]; };
static_assert(sizeof(DuoField) <= core::DUO_MAX && sizeof(DuoCrit) <= core::DUO_MAX, "duo messages fit the radio");

static const float DUO_JOIN = 10.f, DUO_PART = 15.f;    // metres: dreams cohere inside JOIN, part beyond PART
static const float DUO_GHOST = 14.f, DUO_GONE = 34.f;   // the card: solid inside GHOST, a flicker out to GONE
static struct Duo {
    core::DuoSession s;
    bool placed;             // (follower, just arrived: put beside them)
    bool together;           // follower, near enough: their dream is mine
    bool live;               // ...and the mirror has filled: my field is theirs
    float wantT, fieldT, critT, routeT, shimmerT, walkPhase;
    uint16_t fieldNext;
    uint8_t critNext;
    mp::FieldObj* mirror;    // the leader's field in world coordinates (the world's heap)
    uint8_t* have;           // which slots have come
    int haveN;
    mp::FieldCritter crit[mp::CRIT_N];
    bool critHave;
    int cardX0, cardY0, cardX1, cardY1;   // where their card was drawn (overlay px), for taps
    // where they are, as you see them: their reports come ten times a second, so between them they walk on (from
    // their heading and pace) and ease onto each new report rather than hopping to it; mv: how fast they're really
    // moving (m/s), measured, which picks walking or standing (so walking into a tree is standing still)
    bool pOk; float px, py, pyaw, mv;
} s_duo;
#define S s_duo.s

static void duoMyPos(float& x, float& y) { mp::fieldWorldPos(x, y); }
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static float duoDist() { float x, y; duoMyPos(x, y); return s_duo.pOk ? hypotf(s_duo.px - x, s_duo.py - y) : core::duoDistance(S, x, y); }
static bool duoMirroring() { return S.on && s_duo.live; }
static void duoToast(const char* a, const char* b, float sec) { toast(a, b, sec); }
static void duoGift(uint8_t what, int delta) {
    core::Haul& h = core::g_ticket.haul;
    uint8_t& n = what ? h.bugs : h.fish;
    if (delta > 0 && n < 250) n++;
    if (delta < 0 && n) n--;
}

// ---- the leader: what my dream is made of, for the follower ----
static void duoPackObj(const mp::FieldObj& o, DuoObj& d) {
    d.x = (int16_t)lroundf(o.x * 100.f); d.y = (int16_t)lroundf(o.y * 100.f);
    d.a = (uint16_t)lroundf(fminf(o.a * 100.f, 65535.f)); d.b = (uint16_t)lroundf(fminf(o.b * 100.f, 65535.f));
    d.seed = o.seed; d.type = o.type; d.var = o.var; d.flags = (o.solid ? 1 : 0) | (o.wet ? 2 : 0);
    d.radius = (uint8_t)lroundf(fminf(o.radius * 50.f, 255.f));
}
static void duoSendField(int count) {
    const mp::FieldObj* objs = mp::fieldObjects();
    float px, py; duoMyPos(px, py);
    for (int k = 0; k < count; k++) {
        DuoField f; f.px = px; f.py = py; f.first = s_duo.fieldNext; f.n = 0; f.pad = 0;
        for (int i = 0; i < 14 && s_duo.fieldNext + i < mp::FIELD_N; i++) { duoPackObj(objs[s_duo.fieldNext + i], f.o[i]); f.n++; }
        core::duoSendWorld(DM_FIELD, &f, (int)(offsetof(DuoField, o) + f.n * sizeof(DuoObj)));
        s_duo.fieldNext = (uint16_t)(s_duo.fieldNext + f.n >= mp::FIELD_N ? 0 : s_duo.fieldNext + f.n);
    }
}
static void duoSendCritters() {
    const mp::FieldCritter* cr = mp::fieldCritters();
    DuoCrit c; duoMyPos(c.px, c.py); c.first = s_duo.critNext; c.n = 2; c.pad[0] = c.pad[1] = 0;
    c.c[0] = cr[c.first]; c.c[1] = cr[c.first + 1];
    core::duoSendWorld(DM_CRIT, &c, sizeof c);
    s_duo.critNext = (uint8_t)((s_duo.critNext + 2) % mp::CRIT_N);
}
static void duoSendRoute() {
    DuoRoute r{}; int cur;
    r.base = (int16_t)mp::journeyExport(cur, r.biome, 24); r.cur = (int16_t)cur; r.n = 24;
    core::duoSendWorld(DM_ROUTE, &r, sizeof r);
}

// ---- the follower: taking the leader's dream on ----
static void duoApplyMirror() {
    float mx, my; duoMyPos(mx, my);
    mp::FieldObj* objs = mp::fieldObjectsRW();
    for (int i = 0; i < mp::FIELD_N; i++) {
        if (!(s_duo.have[i >> 3] & (1 << (i & 7)))) continue;
        mp::FieldObj o = s_duo.mirror[i]; o.x -= mx; o.y -= my; objs[i] = o;
    }
    if (s_duo.critHave) {
        mp::FieldCritter* cr = mp::fieldCrittersRW();
        for (int i = 0; i < mp::CRIT_N; i++) {
            mp::FieldCritter c = s_duo.crit[i];
            c.x -= mx; c.y -= my; c.tx -= mx; c.ty -= my;
            cr[i] = c;
        }
    }
}
static void duoOnWorld(uint8_t kind, const uint8_t* buf, int n) {   // the planet's own messages
    if (S.leader != 0) return;
    if (kind == DM_FIELD && n >= (int)offsetof(DuoField, o)) {
        DuoField f; memcpy(&f, buf, n < (int)sizeof f ? n : (int)sizeof f);
        if (!s_duo.mirror) { core::worldArray(s_duo.mirror, mp::FIELD_N, false); core::worldArray(s_duo.have, (mp::FIELD_N + 7) / 8, false); }
        if (!s_duo.mirror || !s_duo.have) return;
        for (int i = 0; i < f.n && f.first + i < mp::FIELD_N; i++) {
            const DuoObj& d = f.o[i]; mp::FieldObj& o = s_duo.mirror[f.first + i];
            o.x = f.px + d.x * 0.01f; o.y = f.py + d.y * 0.01f; o.a = d.a * 0.01f; o.b = d.b * 0.01f;
            o.seed = d.seed; o.type = d.type; o.var = d.var; o.solid = d.flags & 1; o.wet = (d.flags & 2) != 0; o.radius = d.radius * 0.02f;
            int s = f.first + i;
            if (!(s_duo.have[s >> 3] & (1 << (s & 7)))) { s_duo.have[s >> 3] |= (uint8_t)(1 << (s & 7)); s_duo.haveN++; }
        }
    } else if (kind == DM_CRIT && n >= (int)sizeof(DuoCrit)) {
        DuoCrit c; memcpy(&c, buf, sizeof c);
        for (int i = 0; i < c.n && c.first + i < mp::CRIT_N; i++) {
            mp::FieldCritter k = c.c[i];
            k.x += c.px; k.y += c.py; k.tx += c.px; k.ty += c.py;   // into world coordinates
            s_duo.crit[c.first + i] = k;
        }
        s_duo.critHave = true;
    } else if (kind == DM_ROUTE && n >= (int)sizeof(DuoRoute) && s_duo.together) {
        DuoRoute r; memcpy(&r, buf, sizeof r);
        mp::journeyMirror(r.cur, r.base, r.biome, r.n);
    }
}

static void duoReset() {
    memset(&s_duo, 0, sizeof s_duo);
    core::duoBegin(S, s_visit && core::g_ticket.duo, duoToast, duoOnWorld, duoGift);
    mp::renderSetPartner(false, 0.f, 0.f);
}

// Every frame, after you've walked (before the creatures and the frame are drawn).
static void duoStep(float dt) {
    if (!S.on) return;
    float myX, myY; duoMyPos(myX, myY);
    core::DuoSurf me{};
    me.x = myX; me.y = myY; me.yaw = currentYaw; me.D = totalDistance; me.t = (millis() - s_t0) / 1000.f; me.speed = currentSpeed;
    me.flags = (s_leave == LV_CALLED ? core::DUOF_LEAVING : 0) | (s_leave >= LV_BEAM ? core::DUOF_BEAMING : 0)
             | (s_duo.together ? core::DUOF_FOLLOWING : 0) | (s_duo.together && !s_duo.live ? core::DUOF_WANT_FIELD : 0)
             | (mp::renderFlashlight() ? core::DUOF_LIGHTS : 0);
    bool wasHere = S.here;
    core::duoStep(S, dt, me);
    if (S.here) {                                                      // them, as seen: walked on and eased in
        float age = fminf((millis() - S.heardMs) / 1000.f, 0.5f), v = S.them.speed * 9.f;
        float tx = S.them.x + cosf(S.them.yaw) * v * age, ty = S.them.y + sinf(S.them.yaw) * v * age;
        float ex = tx - s_duo.px, ey = ty - s_duo.py;
        if (!s_duo.pOk || ex * ex + ey * ey > 16.f) { s_duo.px = tx; s_duo.py = ty; s_duo.pyaw = S.them.yaw; s_duo.mv = 0.f; s_duo.pOk = true; }
        else {
            float k = 1.f - expf(-dt * 6.f), ox = s_duo.px, oy = s_duo.py;
            s_duo.px += ex * k; s_duo.py += ey * k;
            s_duo.pyaw = core::wrapPi(s_duo.pyaw + core::wrapPi(S.them.yaw - s_duo.pyaw) * k);
            float meas = hypotf(s_duo.px - ox, s_duo.py - oy) / fmaxf(dt, 0.001f);
            s_duo.mv += (meas - s_duo.mv) * (1.f - expf(-dt * 5.f));
        }
    } else s_duo.pOk = false;
    if (S.met) s_duo.placed = false;
    if (wasHere && !S.here) {                                          // gone: the mirror goes with them
        s_duo.together = s_duo.live = false; s_duo.critHave = false;
        if (s_duo.have) memset(s_duo.have, 0, (mp::FIELD_N + 7) / 8);
        s_duo.haveN = 0;
    }
    if (S.leader != 0) s_duo.together = s_duo.live = false;
    if (s_duo.shimmerT > 0.f) s_duo.shimmerT -= dt;
    if (S.here && S.leader == 0) {
        float age = (millis() - S.heardMs) / 1000.f;
        // just down beside them: where they are, as far along as they are
        if (!s_duo.placed && S.downT < 6.f) {
            float rx = cosf(S.them.yaw + 1.5708f), ry = sinf(S.them.yaw + 1.5708f);
            mp::fieldSetWorldPos(S.them.x + rx * 2.2f, S.them.y + ry * 2.2f);
            mp::setYaw(S.them.yaw); currentYaw = S.them.yaw;
            totalDistance = S.them.D;
            duoMyPos(myX, myY);
        }
        s_duo.placed = true;
        float d = hypotf(S.them.x - myX, S.them.y - myY);
        bool leaving = (S.them.flags & (core::DUOF_LEAVING | core::DUOF_BEAMING)) != 0;
        if (!s_duo.together && d < DUO_JOIN && !leaving) { s_duo.together = true; s_duo.live = false; s_duo.wantT = 0.f; }
        if (s_duo.together && (d > DUO_PART || leaving)) {
            s_duo.together = s_duo.live = false;
            toast("YOUR DREAMS DRIFT APART", "FOLLOW THE COMPASS BACK", 2.2f);
        }
        if (s_duo.together && !s_duo.live) {
            s_duo.wantT += dt;
            if (s_duo.haveN >= mp::FIELD_N - 4 || (s_duo.wantT > 2.5f && s_duo.haveN > mp::FIELD_N / 2)) {
                s_duo.live = true; s_duo.shimmerT = 0.6f;
                if (S.downT > 4.f) toast("YOUR DREAMS COHERE", "", 1.6f);
                hx::swell(0.35f, 0.15f, 0.5f);
            }
        }
        // their clock is the world's clock
        float err = core::duoClockError(S, (millis() - s_t0) / 1000.f);
        if (fabsf(err) > 5.f) s_t0 -= (int32_t)(err * 1000.f);
        else if (fabsf(err) > 0.03f) s_t0 -= (int32_t)(err * 200.f);
        if (s_duo.live) {
            totalDistance = S.them.D + S.them.speed * 9.f * fminf(age, 0.3f);   // the same distance walked: the same biomes
            duoApplyMirror();
        }
    }
    if (S.here && S.leader == 1 && (S.them.flags & core::DUOF_FOLLOWING)) {   // I lead: what my dream's made of
        if (S.them.flags & core::DUOF_WANT_FIELD) duoSendField(2);            // they're asking: all of it, fast
        else { s_duo.fieldT -= dt; if (s_duo.fieldT <= 0.f) { s_duo.fieldT = 0.1f; duoSendField(1); } }
        s_duo.critT -= dt;  if (s_duo.critT <= 0.f) { s_duo.critT = 0.033f; duoSendCritters(); }
        s_duo.routeT -= dt; if (s_duo.routeT <= 0.f) { s_duo.routeT = 1.f; duoSendRoute(); }
    }
    // the card: where they stand, in the field around me
    float dx = s_duo.px - myX, dy = s_duo.py - myY, d = hypotf(dx, dy);
    mp::renderSetPartner(S.here && s_duo.pOk && d < DUO_GONE, dx, dy);
    if (s_duo.mv > 0.25f) s_duo.walkPhase += dt * (1.3f + 0.9f * fminf(1.f, s_duo.mv / 7.2f)) * 2.f;   // (their steps: from how fast they really go)
}

// After the frame is drawn: the compass (into the frame itself, so the HUD sits in the world's light).
static void duoHud() {
    if (!s_visit) return;
    float mx, my; duoMyPos(mx, my);
    bool fr = S.on && S.here;
    float bearing = fr ? atan2f(s_duo.py - my, s_duo.px - mx) : 0.f;
    mp::renderCompass(currentYaw, fr, bearing, fr ? duoDist() : 0.f, S.pulseT);
}

// ---- their card, on the overlay ----
static bool duoWantsOverlay() { return S.on && S.here && (s_duo.shimmerT > 0.f || S.arriveT > 0.f || S.waveT > 0.f || S.offerT > 0.f || duoDist() < DUO_GONE); }
static uint8_t* s_duoFrame = nullptr;    // one decoded frame (the world's scratch)
static uint8_t* duoFrameBuf() { if (!s_duoFrame) core::worldArray(s_duoFrame, 128 * 128, false); return s_duoFrame; }
static void duoDecode(const mp::PartnerFrame& f, uint8_t* out) {
    const uint8_t* p = mp::PARTNER_RLE + f.at;
    for (int y = 0; y < f.h; y++) {
        uint8_t* row = out + y * f.w;
        for (int x = 0; x < f.w;) {
            uint8_t b = *p++;
            if (b & 0x80) { int n = (b & 0x7F) + 1; memset(row + x, 0, n); x += n; }
            else { int n = b + 1; memcpy(row + x, p, n); p += n; x += n; }
        }
    }
}
static void duoOverlay(uint16_t* o) {
    s_duo.cardX1 = -1;
    if (!S.on || !S.here) return;
    mp::PartnerShot shot;
    bool seen = mp::renderPartnerShot(shot);
    float mx, my; duoMyPos(mx, my);
    float d = duoDist();
    // which way they face, against my line of sight: toward me, away, or across
    float sight = atan2f(s_duo.py - my, s_duo.px - mx);
    float rel = core::wrapPi(s_duo.pyaw - sight);
    bool walking = s_duo.mv > 0.25f;                                   // (really moving: not walking in place against a tree)
    int set, setN; bool flip = false;
    if (fabsf(sinf(rel)) > 0.6f) { set = walking ? mp::PF_WALK_SIDE : mp::PF_STAND_SIDE; setN = walking ? mp::PF_WALK_SIDE_N : 1; flip = sinf(rel) < 0.f; }
    else if (cosf(rel) > 0.f) { set = walking ? mp::PF_WALK_BACK : mp::PF_STAND_BACK; setN = walking ? mp::PF_WALK_BACK_N : 1; }   // facing as I do: their back
    else { set = walking ? mp::PF_WALK_FRONT : mp::PF_STAND_FRONT; setN = walking ? mp::PF_WALK_FRONT_N : 1; }
    const mp::PartnerFrame& fr = mp::PARTNER_FRAMES[set + ((int)s_duo.walkPhase % setN)];
    uint8_t* px = duoFrameBuf();
    if (seen && px) {
        duoDecode(fr, px);
        float k = shot.tall * 2.f / mp::PARTNER_H;             // overlay pixels per art pixel
        int w2 = (int)(fr.w * k), h2 = (int)(fr.h * k), lift = (int)(fr.lift * k);
        int bob = core::frameBobPx;
        int x0 = shot.feetX * 2 - w2 / 2, y0 = shot.feetY * 2 + 1 - lift - h2 - bob;
        // their light: lit as the creatures are lit now (night is dark for them too)
        float tint[3]; mp::renderCardTint(tint);
        // ...and my flashlight, where its pool falls on them (as it falls on everything: warm, nearer brighter)
        uint16_t pal[33]; uint8_t prgb[33][3]; pal[0] = 0;
        for (int i = 0; i < 32; i++) {
            uint16_t c = mp::PARTNER_PAL[i];
            int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
            prgb[i + 1][0] = (uint8_t)(r * tint[0]); prgb[i + 1][1] = (uint8_t)(g * tint[1]); prgb[i + 1][2] = (uint8_t)(b * tint[2]);
            pal[i + 1] = core::rgb565(prgb[i + 1][0], prgb[i + 1][1], prgb[i + 1][2]);
        }
        bool myFlash = mp::renderTorchOn();
        float ppmF = shot.tall / 1.75f;                                         // (frame pixels per metre where they stand)
        // coherence: solid near, a dream-flicker further out, gone past DUO_GONE
        float alpha = d < DUO_GHOST ? 1.f : 1.f - (d - DUO_GHOST) / (DUO_GONE - DUO_GHOST) * 0.85f;
        if (S.arriveT > 0.f) alpha *= 1.f - S.arriveT / 1.6f;     // out of their beam
        if (S.them.flags & core::DUOF_BEAMING) alpha *= 0.35f;
        int lvl = (int)(alpha * 16.f), flick = (int)(millis() / 90) & 3;
        for (int Y = 0; Y < h2; Y++) {
            int sy = (int)(Y / k); if (sy >= fr.h) break;
            int oy = y0 + Y; if (oy < 0 || oy >= 240) continue;
            int fy = (oy + bob) / 2 - shot.y0;                           // the frame row under it (for the mask)
            for (int X = 0; X < w2; X++) {
                int sx = (int)(X / k); if (sx >= fr.w) break;
                int ix = flip ? fr.w - 1 - sx : sx;
                uint8_t v = px[sy * fr.w + ix];
                if (!v) continue;
                int ox = x0 + X; if (ox < 0 || ox >= 320) continue;
                int fx = ox / 2 - shot.x0;
                if (fx >= 0 && fx < shot.w && fy >= 0 && fy < shot.h && !shot.mask[fy * shot.stride + fx]) continue;   // something nearer
                if (lvl < 16 && core::BAYER[((oy + flick) & 3) * 4 + ((ox + flick) & 3)] >= lvl) continue;
                uint16_t c = pal[v];
                if (myFlash) {                                                      // my torch, on them as on anything standing there
                    float hgt = (shot.feetY * 2 + 1 - oy) * 0.5f / ppmF;
                    float I = mp::renderTorchAt(ox * 0.5f, d, hgt);
                    if (I >= 0.14f || (I > 0.03f && core::BAYER[(oy & 3) * 4 + (ox & 3)] < (int)((I - 0.03f) / 0.11f * 16.f)))
                        c = mp::renderTorchColor(prgb[v][0], prgb[v][1], prgb[v][2], I);
                }
                ovPx(o, ox, oy, c);
            }
        }
        s_duo.cardX0 = x0; s_duo.cardY0 = y0; s_duo.cardX1 = x0 + w2; s_duo.cardY1 = y0 + h2;
        // their flashlight: a pool of light on the ground ahead of them (the frame's own colour there, warmed, by an
        // ordered dither pinned to the world, as the sea's beams), and the lamp on their helmet, bright
        if (S.them.flags & core::DUOF_LIGHTS) {
            float ppm = shot.tall * 2.f / 1.75f;                                   // panel pixels per metre, where they stand
            float dark = fmaxf(0.f, fminf(1.f, 1.15f - (tint[0] + tint[1] + tint[2]) * 0.4f));   // (it shows in the dark)
            float fx_ = cosf(s_duo.pyaw), fy_ = sinf(s_duo.pyaw);
            float fR = fx_ * -sinf(currentYaw) + fy_ * cosf(currentYaw), fF = fx_ * cosf(currentYaw) + fy_ * sinf(currentYaw);
            const float AHEAD = 2.2f, RAD = 1.1f;
            float pcx = shot.feetX * 2 + fR * AHEAD * ppm;
            float pcy = shot.feetY * 2 - 1.6f * ppm * (fF * AHEAD) / fmaxf(1.f, d);   // (further off: nearer the horizon)
            float rx = RAD * ppm, ry = fmaxf(2.f, rx * fminf(0.6f, 1.6f / fmaxf(1.f, d)));   // (the ground, foreshortened)
            const uint8_t* fbp = core::frameBuffer(); const uint8_t* rgb = core::framePaletteRGB();
            int bx0 = imax(0, (int)(pcx - rx)), bx1 = imin(319, (int)(pcx + rx)), by0 = imax(0, (int)(pcy - ry)), by1 = imin(239, (int)(pcy + ry));
            for (int Y = by0; Y <= by1; Y++)
                for (int X = bx0; X <= bx1; X++) {
                    float qx = (X - pcx) / rx, qy = (Y - pcy) / ry, q = qx * qx + qy * qy;
                    if (q >= 1.f) continue;
                    uint16_t& qq = o[Y * 320 + X];
                    float lv = (1.f - q) * (0.4f + 0.6f * (1.f - q)) * dark;
                    if (core::BAYER[(Y & 3) * 4 + (X & 3)] >= (int)(lv * 19.f)) continue;
                    int c0, c1, c2;                                                 // (over my own torch's light too, if it's there)
                    if (qq) { c0 = (qq >> 8) & 0xF8; c1 = (qq >> 3) & 0xFC; c2 = (qq << 3) & 0xF8; }
                    else { const uint8_t* c = rgb + fbp[(Y >> 1) * 160 + (X >> 1)] * 3; c0 = c[0]; c1 = c[1]; c2 = c[2]; }
                    float a = 0.35f + 0.3f * lv;
                    uint16_t col = core::rgb565((int)(c0 + (255 - c0) * a), (int)(c1 + (232 - c1) * a), (int)(c2 + (176 - c2) * a));
                    qq = col ? col : 0x0821;
                }
            ovMark(bx0, by0, bx1, by1);                                    // (cleared next frame with the rest)
            // the lamp: on the helmet, where it faces (none seen from behind)
            if (set != mp::PF_STAND_BACK && set != mp::PF_WALK_BACK) {
                bool side = set == mp::PF_STAND_SIDE || set == mp::PF_WALK_SIDE;
                int lx = x0 + w2 / 2 + (side ? (flip ? -1 : 1) * (int)(w2 * 0.22f) : 0), ly = y0 + (int)(h2 * 0.13f);
                int r = side ? imax(2, (int)(0.12f * ppm)) : imin(14, imax(3, (int)(0.28f * ppm)));
                const uint16_t BL = core::rgb565(255, 248, 225);
                for (int yy = -r; yy <= r; yy++) for (int xx = -r; xx <= r; xx++) {
                    int X = lx + xx, Y = ly + yy; float q = (float)(xx * xx + yy * yy) / (float)(r * r);
                    if (q >= 1.f || (unsigned)X >= 320u || (unsigned)Y >= 240u) continue;
                    if (q < 0.15f || core::BAYER[(Y & 3) * 4 + (X & 3)] < (int)((1.f - q) * (1.f - q) * 13.f * (0.4f + 0.6f * dark))) ovPx(o, X, Y, BL);
                }
            }
        }
        // their beam (arriving, or going back up)
        if (S.arriveT > 0.f || (S.them.flags & core::DUOF_BEAMING)) {
            float w = S.arriveT > 0.f ? S.arriveT / 1.6f : 1.f;
            ovBeam(o, shot.feetX * 2, 0, shot.feetY * 2, 0.4f + 0.8f * w * k, S.downT, S.arriveT <= 0.f);
        }
        // a wave: a little bubble over them; an offer: what they hold out
        if (S.waveT > 0.f || S.offerT > 0.f) {
            const char* m = S.offerT > 0.f ? (S.offerWhat ? "BUG?" : "FISH?") : "HI!";
            int tw = core::uiTextWidth(m, 1), bx = shot.feetX * 2 - tw / 2, by = y0 - 14;
            if (by < 30) by = 30;
            ovRect(o, bx - 3, by - 3, tw + 6, 14, core::rgb565(20, 26, 40));
            ovText(o, bx, by, m, S.offerT > 0.f ? core::rgb565(255, 196, 90) : core::rgb565(150, 235, 220), 1);
        }
    }
    if (s_duo.shimmerT > 0.f) ovDissolve(s_duo.shimmerT / 0.6f * 0.55f, core::rgb565(210, 240, 236));   // the dreams cohering
    if (S.comeT > 0.f && !seen) {                                       // "come over here": an arrow at the edge, their way
        float r = core::wrapPi(sight - currentYaw);
        int ax = r < 0 ? 18 : 302, ay = 120, dir = r < 0 ? -1 : 1;
        if (((int)(S.comeT * 6.f)) & 1) for (int yy = -10; yy <= 10; yy++) for (int xx = 0; xx <= 10 - abs(yy); xx++) ovPx(o, ax + dir * xx, ay + yy, core::rgb565(255, 160, 220));
    }
}

// ---- touch ----
static void duoTake() { core::duoTake(S); }
static void duoWave() { core::duoWave(S); }
static bool duoOffer() {
    core::Haul& h = core::g_ticket.haul;
    if (!h.fish && !h.bugs) { toast("NOTHING IN YOUR HOLD", "CATCH A FISH OR JAR A BUG TO TRADE", 2.f); return false; }
    return core::duoOffer(S, h.fish ? 0 : 1);
}
static bool duoCardHit(int x, int y) { return s_duo.cardX1 > s_duo.cardX0 && x >= s_duo.cardX0 - 8 && x <= s_duo.cardX1 + 8 && y >= s_duo.cardY0 - 8 && y <= s_duo.cardY1 + 8; }
static bool duoTap(int x, int y) {
    if (!S.on || !S.here || s_leave != LV_NONE) return false;
    if (duoCardHit(x, y)) {
        if (S.offerT > 0.f) duoTake();                                     // take what they hold out
        else duoWave();
        return true;
    }
    if (y < 34 && x > 80 && x < 240) { core::duoCallOver(S); return true; }   // the compass: "come over here"
    return false;
}
static bool duoHold(int x, int y) {                                          // hold their card: offer a specimen
    if (!S.on || !S.here || !duoCardHit(x, y) || s_leave != LV_NONE) return false;
    duoOffer();
    return true;
}
static void duoScanned(uint32_t key, const char* name) { core::duoScanned(S, key, name); }
