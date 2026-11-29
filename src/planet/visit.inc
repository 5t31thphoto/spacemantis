// ============================================================
//  A visit from space (part of main.cpp). The ship beamed you down (src/space/worlds.inc); everything you log
//  down here earns exploration data in the pilot's logbook (core/logbook.h), and what you catch rides home in
//  the hold. Tap a creature to scan it. Hold A to call the ship: it comes down out of the sky and the teal
//  beam takes you back up.
// ============================================================
static bool s_visit = false;              // down from the ship (false: MantisPlanet on its own)
enum : uint8_t { LV_NONE, LV_CALLED, LV_BEAM, LV_FADE, LV_GONE };
static uint8_t s_leave = LV_NONE;
static float s_leaveT = 0.f;
static float s_arriveT = 0.f;             // the beam you came down in, fading
static int s_scanI = -1;                  // the creature being read
static uint32_t s_scanSeed = 0;
static float s_scanT = 0.f;
static float s_scanLost = 0.f;            // seconds the creature has been out of sight (a moment is forgiven)
static uint32_t s_scanned[16];            // creatures already read this visit
static int s_scannedN = 0;
static char s_toast[2][44];
static float s_toastT = 0.f;
static bool s_ovDirty = false;            // the overlay carries something this visit drew
static bool s_ovClean = false;
static int s_bx0 = 320, s_by0 = 240, s_bx1 = -1, s_by1 = -1;   // what's on the overlay now (see ovMark)            // ...or nothing at all (cleared by box: no full clear needed)

static const float SCAN_TIME = 1.1f;
// the surface duo (duo.inc, after this file)
static void duoScanned(uint32_t speciesKey, const char* name);
static bool duoWantsOverlay();
static void duoOverlay(uint16_t* o);
static const float CALL_TIME = 2.6f, BEAM_TIME = 1.7f, FADE_TIME = 0.8f;

static void leaveReset() {
    s_visit = true; s_leave = LV_NONE; s_leaveT = 0.f; s_arriveT = 1.6f;
    s_scanI = -1; s_scanT = 0.f; s_scannedN = 0; s_toastT = 0.f; s_ovDirty = false; s_ovClean = false;
    s_bx0 = 320; s_by0 = 240; s_bx1 = -1; s_by1 = -1;
    memset(&core::g_ticket.haul, 0, sizeof(core::g_ticket.haul));
    mp::renderSetCritterScale(core::g_ticket.recipe.creatureScale > 0.f ? core::g_ticket.recipe.creatureScale : 1.f);
    core::SkyClock sc = {core::g_ticket.recipe.dayOffset, 0.0004f, core::g_ticket.recipe.sunPeak, core::g_ticket.recipe.daySpeed / 600.f};
    core::skyClockSet(sc);
}

static void toast(const char* a, const char* b, float sec) {
    snprintf(s_toast[0], sizeof s_toast[0], "%s", a ? a : "");
    snprintf(s_toast[1], sizeof s_toast[1], "%s", b ? b : "");
    s_toastT = sec;
}

// ---- the haul: each new thing logged pays data; specimens ride home ----
static const char* const CRIT_NAME[] = {"GRAZER", "HOPPER", "FLOCKER", "FLUTTERWING", "PADDLER", "DAMBUILDER", "CLIMBER", "KOI", "BASKER"};
// Every world names its own creatures: a syllable or two from the world's seed and the kind, then what it does.
static const char* critterName(uint8_t kind) {
    static char b[28];
    static const char* const A[16] = {"VEL", "OR", "THA", "KESS", "MIR", "ZU", "NAL", "QUO", "SER", "DRA", "IL", "PHE", "RU", "XAN", "TEM", "BO"};
    static const char* const B[8] = {"", "TH", "RA", "VI", "NE", "LO", "SK", "MA"};
    uint32_t h = core::hash32(core::g_ticket.worldKey ^ (0xC417u * (kind + 1)));
    snprintf(b, sizeof b, "%s%s %s", A[h & 15], B[(h >> 4) & 7], CRIT_NAME[kind < 9 ? kind : 0]);
    return s_visit ? b : CRIT_NAME[kind < 9 ? kind : 0];
}
static void logCatch(uint32_t speciesKey, uint16_t value, const char* what, bool specimenFish, bool specimenBug) {
    if (!s_visit) return;
    core::Haul& h = core::g_ticket.haul;
    bool fresh = false;
    uint32_t pay = core::logSpecies(core::g_ticket.worldKey, speciesKey, value, &fresh);
    h.data += pay;
    if (fresh) h.species++;
    if (specimenFish && h.fish < 250) { h.fish++; core::logbook().fishLanded++; }
    if (specimenBug && h.bugs < 250) { h.bugs++; core::logbook().bugsJarred++; }
    char b[44];
    snprintf(b, sizeof b, "%s +%dCR DATA", fresh ? "NEW SPECIES" : "LOGGED", (int)pay);
    toast(what, b, 2.4f);
}

// ---- the scanner: tap a creature; the brackets close on it while it's read ----
static bool scannedAlready(uint32_t seed) { for (int i = 0; i < s_scannedN; i++) if (s_scanned[i] == seed) return true; return false; }
static bool scanTryTap(int x, int y) {
    if (!s_visit || s_leave != LV_NONE) return false;
    const mp::FieldCritter* cr = mp::fieldCritters();
    int best = -1, bestD = 1 << 30;
    for (int i = 0; i < mp::CRIT_N; i++) {
        int px, py, tall;
        if (!mp::renderCritterAt(i, px, py, tall)) continue;
        int dx = x - px, dy = y - (py - tall / 2), r = tall / 2 + 22;
        int d = dx * dx + dy * dy;
        if (d < r * r && d < bestD) { bestD = d; best = i; }
    }
    if (best < 0) return false;
    if (scannedAlready(cr[best].seed)) { toast(critterName(cr[best].kind), "ALREADY SCANNED", 1.4f); return true; }
    s_scanI = best; s_scanSeed = cr[best].seed; s_scanT = 0.f; s_scanLost = 0.f;
    hx::tap(80, 20);
    return true;
}
static void scanTick(float dt) {
    if (s_scanI < 0) return;
    const mp::FieldCritter& c = mp::fieldCritters()[s_scanI];
    int px, py, tall;
    bool seen = c.on && c.seed == s_scanSeed && mp::renderCritterAt(s_scanI, px, py, tall);
    if (!seen) {
        s_scanLost += dt;
        if (!c.on || c.seed != s_scanSeed || s_scanLost > 0.8f) { s_scanI = -1; toast("SCAN LOST", "KEEP IT IN VIEW", 1.4f); }
        return;
    }
    s_scanLost = 0.f;
    s_scanT += dt;
    if (((int)(s_scanT * 10.f)) != ((int)((s_scanT - dt) * 10.f))) hx::tap((uint8_t)(50 + 60 * s_scanT / SCAN_TIME), 14);
    if (s_scanT < SCAN_TIME) return;
    if (s_scannedN < 16) s_scanned[s_scannedN++] = s_scanSeed;
    uint8_t k = c.kind < 9 ? c.kind : 0;
    core::g_ticket.haul.scans++;
    logCatch(0x5C40u + k * 16u + c.variant, (uint16_t)(k == mp::CR_DEER ? 60 : 35), critterName(k), false, false);
    duoScanned(0x5C40u + k * 16u + c.variant, critterName(k));
    hx::confirmMute(false);
    s_scanI = -1;
}

// ---- calling the ship ----
static void callShip() {
    if (!s_visit || s_leave != LV_NONE) return;
    if (mp::jarActive()) mp::jarClose();
    if (mp::wallActive()) mp::wallClose();
    s_leave = LV_CALLED; s_leaveT = 0.f; s_scanI = -1;
    toast("SHIP CALLED", "STAND BY FOR TRANSPORT", 2.f);
    hx::swell(0.4f, 0.6f, 0.8f);
    mp::sfxMoment(mp::MOMENT_GOLDEN);
}

// ---- drawing into the overlay (plain RGB565, 0 = transparent) ----
// What's on the overlay: a box, so a frame clears (and the screen core composites) only that, not the whole 150 KB.
static inline void ovMark(int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > 319) x1 = 319; if (y1 > 239) y1 = 239;
    if (x0 < s_bx0) s_bx0 = x0; if (y0 < s_by0) s_by0 = y0; if (x1 > s_bx1) s_bx1 = x1; if (y1 > s_by1) s_by1 = y1;
}
static void ovClearBox(uint16_t* o) {
    if (s_bx1 >= s_bx0) for (int y = s_by0; y <= s_by1; y++) memset(o + y * 320 + s_bx0, 0, (size_t)(s_bx1 - s_bx0 + 1) * 2);
    s_bx0 = 320; s_by0 = 240; s_bx1 = -1; s_by1 = -1;
}
static inline void ovPx(uint16_t* o, int x, int y, uint16_t c) {
    if ((unsigned)x >= 320u || (unsigned)y >= 240u) return;
    o[y * 320 + x] = c ? c : 0x0821;
    if (x < s_bx0) s_bx0 = x; if (x > s_bx1) s_bx1 = x; if (y < s_by0) s_by0 = y; if (y > s_by1) s_by1 = y;
}
static void ovText(uint16_t* o, int x, int y, const char* s, uint16_t c, int size) {
    core::uiText(o, 320, 240, x, y, s, c, size);
    ovMark(x - 1, y - 1, x + core::uiTextWidth(s, size) + 1, y + 8 * size + 1);
}
static void ovDissolve(float k, uint16_t c) { core::overlayDissolve(k, c); if (k > 0.f) ovMark(0, 0, 319, 239); }
static void ovRect(uint16_t* o, int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) ovPx(o, x + i, y + j, c); }
static void ovShip(uint16_t* o, int cx, int cy, int wpx) {
    const core::Sprite& s = core::g_ticket.ship;
    if (!s.w) { ovRect(o, cx - wpx / 2, cy - 6, wpx, 12, core::rgb565(120, 130, 150)); return; }   // no art (the desktop): a silhouette
    int ih = wpx * s.h / s.w, x0 = cx - wpx / 2, y0 = cy - ih / 2;
    for (int j = 0; j < ih; j++) for (int i = 0; i < wpx; i++) {
        uint16_t c = s.at(i * s.w / wpx, j * s.h / ih);
        if (c) ovPx(o, x0 + i, y0 + j, c);
    }
}
static void ovPlot(int x, int y, uint16_t c, void* ctx) { ovPx((uint16_t*)ctx, x, y, c); }
static void ovBeam(uint16_t* o, int cx, int top, int bot, float w, float t, bool up) {
    const uint16_t outer = core::rgb565(0, 115, 115), inner = core::rgb565(90, 230, 220);
    int wO = (int)(10 * w), wI = (int)(4 * w);
    for (int y = top; y < bot; y++) {
        float wob = 1.f + 0.18f * sinf(y * 0.11f + t * 14.f);
        int a = (int)(wO * wob), b = (int)(wI * wob);
        for (int x = -a; x <= a; x++) if (((x + y) & 1) || abs(x) <= b) ovPx(o, cx + x, y, abs(x) <= b ? inner : outer);   // a dithered glow round a solid core
    }
    for (int k = 0; k < 22; k++) {   // sparkles on the beam
        float u = fmodf(t * 0.8f + k * 0.0455f, 1.f);
        int y = up ? (int)(bot - u * (bot - top)) : (int)(top + u * (bot - top));
        int x = cx + (int)(sinf(k * 2.3f + t * 6.f) * wO * 1.1f);
        ovPx(o, x, y, core::rgb565(220, 255, 250));
    }
    core::plasmaArcs(cx, top, bot, wO, t, 0x7EA1u, 4, w > 1.2f ? 1.4f : 1.f, ovPlot, o);   // and it crackles green
}

// Each frame of a visit: the scanner, the toast, leaving; returns true if it drew into the overlay.
static void visitFrame(float dt) {
    bool torch = mp::renderTorchOn();
    if (!s_visit) {                                             // (no visit: only the flashlight uses the overlay)
        if (mp::fishingView().state == mp::FS_LANDED) return;
        uint16_t* o = core::overlayBuffer();
        if (!o) return;
        if (s_ovDirty || s_ovClean) ovClearBox(o);
        if (!torch) { if (s_ovDirty) core::overlayEnable(false); s_ovDirty = false; s_ovClean = true; return; }
        int x0, y0, x1, y1; mp::renderTorch(o, x0, y0, x1, y1);
        if (x1 >= x0) ovMark(x0, y0, x1, y1);
        s_ovDirty = true; s_ovClean = false;
        if (s_bx1 >= s_bx0) core::overlayEnableRows(s_by0, s_by1); else core::overlayEnable(false);
        return;
    }
    if (M5.BtnA.wasHold()) callShip();
    scanTick(dt);
    if (s_toastT > 0.f) s_toastT -= dt;
    if (s_arriveT > 0.f) s_arriveT -= dt;
    if (s_leave != LV_NONE) {
        s_leaveT += dt;
        if (s_leave == LV_CALLED && s_leaveT > CALL_TIME) { s_leave = LV_BEAM; s_leaveT = 0.f; hx::swell(0.6f, 0.2f, 1.2f); mp::sfxMoment(mp::MOMENT_RAINBOW); }
        else if (s_leave == LV_BEAM && s_leaveT > BEAM_TIME) { s_leave = LV_FADE; s_leaveT = 0.f; }
        else if (s_leave == LV_FADE && s_leaveT > FADE_TIME) { s_leave = LV_GONE; core::worldGo(core::W_SPACE); }
        if (s_leave == LV_BEAM) hx::hum(hx::HUM_BEAM, 0.3f, 6.f, 0.2f);
    }
    bool draw = torch || s_leave != LV_NONE || s_scanI >= 0 || s_toastT > 0.f || s_arriveT > 0.f || duoWantsOverlay();
    bool trophyUp = mp::fishingView().state == mp::FS_LANDED;
    if (trophyUp) return;                                       // the trophy card has the overlay
    if (!draw) { if (s_ovDirty) { if (uint16_t* o = core::overlayBuffer()) ovClearBox(o); core::overlayEnable(false); s_ovDirty = false; s_ovClean = true; } return; }
    uint16_t* o = core::overlayBuffer();
    if (!o) return;
    if (s_ovDirty || s_ovClean) ovClearBox(o);
    else { core::overlayClear(); s_bx0 = 320; s_by0 = 240; s_bx1 = -1; s_by1 = -1; }   // (the trophy card may have left something)
    s_ovDirty = true; s_ovClean = false;
    if (torch) { int x0, y0, x1, y1; mp::renderTorch(o, x0, y0, x1, y1); if (x1 >= x0) ovMark(x0, y0, x1, y1); }   // my flashlight's light
    duoOverlay(o);                                              // the other pilot, under everything else here
    // the beam you came down in, fading off the glass
    if (s_arriveT > 0.f) {
        float k = s_arriveT / 1.6f;
        ovBeam(o, 160, 0, (int)(240 * (0.4f + 0.6f * k)), k, s_arriveT, false);
        float wash = (k - 0.45f) / 0.55f;                       // out of the white the ride down ended in
        if (wash > 0.f) ovDissolve(wash, wash > 0.7f ? core::rgb565(240, 255, 252) : core::rgb565(110, 235, 225));
    }
    // the scanner's brackets close on the creature
    if (s_scanI >= 0) {
        int px, py, tall;
        if (mp::renderCritterAt(s_scanI, px, py, tall)) {
            float u = s_scanT / SCAN_TIME;
            int r = (int)(tall * (1.4f - 0.6f * u)) + 8, cy = py - tall / 2;
            uint16_t c = core::rgb565(180, 120, 255);
            for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2) {
                ovRect(o, px + sx * r - (sx > 0 ? 7 : 0), cy + sy * r, 8, 2, c);
                ovRect(o, px + sx * r, cy + sy * r - (sy > 0 ? 7 : 0), 2, 8, c);
            }
            ovRect(o, px - 20, cy + r + 6, 40, 3, core::rgb565(40, 30, 70));
            ovRect(o, px - 20, cy + r + 6, (int)(40 * u), 3, c);
        }
    }
    // the ship comes down out of the sky, beams you up, and the world fades
    if (s_leave != LV_NONE) {
        float t = s_leave == LV_CALLED ? s_leaveT / CALL_TIME : 1.f;
        float e = 1.f - (1.f - t) * (1.f - t);
        int shipY = (int)(-90 + e * 160.f + sinf(s_leaveT * 2.f) * 2.f);
        int shipX = 160 + (int)((1.f - e) * 60.f);
        if (s_leave >= LV_BEAM) {
            float w = s_leave == LV_BEAM ? fminf(1.f, s_leaveT / 0.3f) : 1.f;
            ovBeam(o, shipX, shipY + 30, 240, w * 1.5f, s_leaveT, true);
        }
        ovShip(o, shipX, shipY, 168);   // big in the sky: your ship, come down for you
        if (s_leave == LV_FADE) {
            float k = s_leaveT / FADE_TIME;
            ovDissolve(k, k > 0.8f ? core::rgb565(240, 255, 252) : core::rgb565(110, 235, 225));   // into the white the ride up starts in
        }
    }
    if (s_toastT > 0.f && s_leave < LV_FADE) {
        ovText(o, 160 - core::uiTextWidth(s_toast[0], 2) / 2, 34, s_toast[0], core::rgb565(230, 240, 255), 2);   // (below the compass)
        if (s_toast[1][0]) ovText(o, 160 - core::uiTextWidth(s_toast[1], 1) / 2, 54, s_toast[1], core::rgb565(150, 235, 220), 1);
    }
    if (s_bx1 >= s_bx0) core::overlayEnableRows(s_by0, s_by1); else core::overlayEnable(false);
}
