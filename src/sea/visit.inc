// ============================================================
//  A dive from space (part of main.cpp). The ship dropped the sub on a plum beam (src/space/worlds.inc); every
//  creature scanned down here earns exploration data in the pilot's logbook (core/logbook.h). To go home, hold A
//  for the chart and tap RECALL SUB: the beam comes down through the water, full of cyan sparks, and takes you up.
// ============================================================
static bool s_visit = false;              // down from the ship (false: Seadiver on its own)
enum : uint8_t { RC_NONE, RC_BEAM, RC_FADE, RC_GONE };
static uint8_t s_recall = RC_NONE;
static float s_recallT = 0.f;
static float s_arriveT = 0.f;
static char s_toast[2][44];
static float s_toastT = 0.f;
static bool s_ovDirty = false;
static const float RECALL_TIME = 2.4f, RFADE_TIME = 0.9f;

static void visitReset() {
    s_visit = true; s_recall = RC_NONE; s_recallT = 0.f; s_arriveT = 1.6f; s_toastT = 0.f; s_ovDirty = false;
    memset(&core::g_ticket.haul, 0, sizeof(core::g_ticket.haul));
    sea::g_recallChip = true;
    core::SkyClock sc = {core::g_ticket.recipe.dayOffset, 0.0002f, core::g_ticket.recipe.sunPeak, core::g_ticket.recipe.daySpeed / 600.f};
    core::skyClockSet(sc);
}
static void seaToast(const char* a, const char* b, float sec) {
    snprintf(s_toast[0], sizeof s_toast[0], "%s", a ? a : "");
    snprintf(s_toast[1], sizeof s_toast[1], "%s", b ? b : "");
    s_toastT = sec;
}
// a creature read by the scanner: data for the logbook (more for a species this world has never shown you)
static void visitLogScan(uint8_t sp) {
    if (!s_visit) return;
    core::Haul& h = core::g_ticket.haul;
    bool fresh = false;
    uint32_t pay = core::logSpecies(core::g_ticket.worldKey, 0x5EA000u + sp, 45, &fresh);
    h.data += pay; h.scans++;
    if (fresh) h.species++;
    char b[44]; snprintf(b, sizeof b, "%s +%dCR DATA", fresh ? "NEW TO THE LOG" : "LOGGED", (int)pay);
    seaToast(nullptr, b, 2.2f);
}
static void recallSub() {
    if (!s_visit || s_recall != RC_NONE) return;
    s_recall = RC_BEAM; s_recallT = 0.f;
    hx::swell(0.5f, 0.4f, 1.2f);
    sea::sfxMoment(sea::MOMENT_PRISM);
}

static inline void svPx(uint16_t* o, int x, int y, uint16_t c) { if ((unsigned)x < 320u && (unsigned)y < 240u) o[y * 320 + x] = c ? c : 0x0821; }
// the plum beam, straight down through the water, with cyan sparks swirling up it
static void plumBeam(uint16_t* o, float w, float t, int bot) {
    const uint16_t outer = core::rgb565(120, 30, 100), inner = core::rgb565(210, 90, 180), spark = core::rgb565(90, 240, 255);
    int wO = (int)(34 * w), wI = (int)(14 * w);
    for (int y = 0; y < bot; y++) {
        float wob = 1.f + 0.12f * sinf(y * 0.07f + t * 9.f);
        int a = (int)(wO * wob), b = (int)(wI * wob);
        for (int x = -a; x <= a; x++) if (((x + y) & 1) == 0 || abs(x) <= b) svPx(o, 160 + x, y, abs(x) <= b ? inner : outer);
    }
    for (int k = 0; k < 40; k++) {
        float u = fmodf(t * 0.7f + k * 0.025f, 1.f);
        int y = (int)(bot - u * bot);
        int x = 160 + (int)(sinf(k * 2.7f + t * 4.f + u * 6.f) * wO * 1.3f);
        svPx(o, x, y, spark); svPx(o, x + 1, y, spark); svPx(o, x, y + 1, spark);
    }
}

static void visitFrame(float dt) {
    if (!s_visit) return;
    if (s_toastT > 0.f) s_toastT -= dt;
    if (s_arriveT > 0.f) s_arriveT -= dt;
    if (s_recall != RC_NONE) {
        s_recallT += dt;
        hx::hum(hx::HUM_BEAM, 0.3f, 5.f, 0.3f);
        if (s_recall == RC_BEAM && s_recallT > RECALL_TIME) { s_recall = RC_FADE; s_recallT = 0.f; }
        else if (s_recall == RC_FADE && s_recallT > RFADE_TIME) { s_recall = RC_GONE; core::worldGo(core::W_SPACE); }
    }
    if (sea::cardKind() != sea::CARD_NONE) return;            // a card has the overlay
    bool draw = s_recall != RC_NONE || s_toastT > 0.f || s_arriveT > 0.f;
    if (!draw) { if (s_ovDirty) { core::overlayClear(); core::overlayEnable(false); s_ovDirty = false; } return; }
    uint16_t* o = core::overlayBuffer();
    if (!o) return;
    core::overlayClear();
    s_ovDirty = true;
    if (s_arriveT > 0.f) {
        float k = s_arriveT / 1.6f;
        plumBeam(o, k, s_arriveT, 240);
        if (k > 0.75f) for (int y = 0; y < 240; y += 2) for (int x = (y >> 1) & 1; x < 320; x += 2)
            if (((x * 7 + y * 13) & 15) < (int)((k - 0.75f) / 0.25f * 15.f)) { svPx(o, x, y, core::rgb565(150, 60, 140)); svPx(o, x + 1, y, core::rgb565(150, 60, 140)); }
    }
    if (s_recall != RC_NONE) {
        float w = s_recall == RC_BEAM ? fminf(1.f, s_recallT / 0.5f) : 1.f + s_recallT * 4.f;
        plumBeam(o, w, s_recallT, 240);
        if (s_recall == RC_FADE) {
            float k = s_recallT / RFADE_TIME;
            for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++)
                if (((x * 7 + y * 13) & 15) < (int)(k * 16.f)) svPx(o, x, y, k > 0.8f ? core::rgb565(255, 255, 255) : core::rgb565(150, 60, 140));
        } else core::uiText(o, 320, 240, 160 - core::uiTextWidth("RECALLING THE SUB", 2) / 2, 44, "RECALLING THE SUB", core::rgb565(160, 245, 255), 2);
    }
    if (s_toastT > 0.f && s_recall == RC_NONE) {
        if (s_toast[0][0]) core::uiText(o, 320, 240, 160 - core::uiTextWidth(s_toast[0], 2) / 2, 18, s_toast[0], core::rgb565(230, 240, 255), 2);
        if (s_toast[1][0]) core::uiText(o, 320, 240, 160 - core::uiTextWidth(s_toast[1], 1) / 2, 200, s_toast[1], core::rgb565(255, 196, 90), 1);
    }
    core::overlayEnable(true);
}
