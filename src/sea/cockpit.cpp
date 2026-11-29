#include "cockpit.h"
#include "cockpit_art.h"
#include "field.h"
#include "scene.h"
#include "render.h"
#include "helm.h"
#include "../core/display.h"
#include "../core/font.h"
#include "../core/settings.h"
#include "../core/mem.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

namespace sea {

static bool s_on = false, s_full = true;
static int s_bx0 = 320, s_by0 = 240, s_bx1 = -1, s_by1 = -1;   // what effects touched last frame
static float s_sweep = 0.f, s_t = 0.f;
static uint16_t* s_rowAt = nullptr;                           // where each row of the art starts (the world's)
static bool s_mate = false; static float s_mateX = 0.f, s_mateY = 0.f;
void cockpitMate(bool on, float x, float y) { s_mate = on; s_mateX = x; s_mateY = y; }

bool cockpitOn() { return s_on; }
void cockpitInvalidate() { s_full = true; }
void cockpitLoad() { s_on = core::settingViewLoad("sub") == 1; s_full = true; }
void cockpitSet(bool on) {
    if (on == s_on) return;
    s_on = on; s_full = true;
    core::settingViewSave("sub", on ? 1 : 0);
    if (!on) { core::overlayClear(); core::overlayEnable(false); }
}
void cockpitMark(int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > 319) x1 = 319; if (y1 > 239) y1 = 239;
    if (x0 < s_bx0) s_bx0 = x0; if (y0 < s_by0) s_by0 = y0; if (x1 > s_bx1) s_bx1 = x1; if (y1 > s_by1) s_by1 = y1;
}
void cockpitShow() {
    if (s_on) core::overlayEnableRows(0, 239);                           // (the canopy spans every row)
    else if (s_bx1 >= s_bx0) core::overlayEnableRows(s_by0, s_by1);
    else core::overlayEnable(false);
}

// ---- the art: one row at a time (run-length coded; see cockpit_art.h) ----
static bool rowIndex() {
    if (s_rowAt) return true;
    core::worldArray(s_rowAt, 241, false);
    if (!s_rowAt) return false;
    uint32_t p = 0;
    for (int y = 0; y < 240; y++) {
        s_rowAt[y] = (uint16_t)p;
        for (int x = 0; x < 320;) {
            uint8_t b = COCKPIT_RLE[p++];
            if (b & 0x80) x += (b & 0x7F) + 1;
            else { int n = b + 1; p += n; x += n; }
        }
    }
    return true;
}
static void decodeRow(int y, uint16_t* out) {
    const uint8_t* p = COCKPIT_RLE + s_rowAt[y];
    for (int x = 0; x < 320;) {
        uint8_t b = *p++;
        if (b & 0x80) { int n = (b & 0x7F) + 1; memset(out + x, 0, n * 2); x += n; }
        else { int n = b + 1; for (int i = 0; i < n; i++) out[x + i] = COCKPIT_PAL[p[i] - 1]; p += n; x += n; }
    }
}
static void restore(uint16_t* o, int x0, int y0, int x1, int y1) {   // the canopy back over a box
    static uint16_t row[320];
    for (int y = y0; y <= y1; y++) { decodeRow(y, row); memcpy(o + y * 320 + x0, row + x0, (size_t)(x1 - x0 + 1) * 2); }
}

// ---- drawing the instruments ----
static const uint16_t BG = core::rgb565(3, 16, 15), DIM = core::rgb565(0, 84, 44), GRN = core::rgb565(40, 255, 90),
                      MID = core::rgb565(20, 170, 70), AMB = core::rgb565(255, 190, 60), TEAL = core::rgb565(0, 170, 160);
static inline void px(uint16_t* o, int x, int y, uint16_t c) { if ((unsigned)x < 320u && (unsigned)y < 240u) o[y * 320 + x] = c; }
static void fill(uint16_t* o, int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px(o, x + i, y + j, c); }
static void line(uint16_t* o, int x0, int y0, int x1, int y1, uint16_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) { px(o, x0, y0, c); if (x0 == x1 && y0 == y1) return; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}
// a 3x5 face for the readouts: digits, and the few letters the dash says
static const uint8_t G35[16][5] = {{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},{7,4,7,1,7},{7,4,7,5,7},{7,1,1,2,2},{7,5,7,5,7},{7,5,7,1,7},
                                   {5,7,7,5,5} /*M*/, {5,7,7,5,5} /*N*/, {7,4,6,4,7} /*E*/, {7,4,7,1,7} /*S*/, {5,5,7,7,5} /*W*/, {7,4,6,4,4} /*F*/};
static int glyph(char c) { return c >= '0' && c <= '9' ? c - '0' : c == 'M' ? 10 : c == 'N' ? 11 : c == 'E' ? 12 : c == 'S' ? 13 : c == 'W' ? 14 : c == 'F' ? 15 : -1; }
static int textW(const char* s, int k) { return (int)strlen(s) * 4 * k - k; }
static void text(uint16_t* o, int x, int y, const char* s, uint16_t c, int k) {
    for (; *s; s++, x += 4 * k) {
        int g = glyph(*s); if (g < 0) continue;
        for (int yy = 0; yy < 5; yy++) for (int xx = 0; xx < 3; xx++) if (G35[g][yy] & (4 >> xx)) fill(o, x + xx * k, y + yy * k, k, k, c);
    }
}
static void dial(uint16_t* o, const CockpitSlot& s, float v, bool warn) {   // a round gauge: a needle from -135 to +135 degrees
    int cx = s.x + s.w / 2, cy = s.y + s.h / 2, r = (s.w < s.h ? s.w : s.h) / 2;
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { int d = i * i + j * j; if (d <= r * r) px(o, cx + i, cy + j, d >= (r - 1) * (r - 1) ? DIM : BG); }
    v = v < 0.f ? 0.f : v > 1.f ? 1.f : v;
    float a = (-135.f + 270.f * v) * 0.0174533f;
    line(o, cx, cy, cx + (int)lroundf(sinf(a) * (r - 1)), cy - (int)lroundf(cosf(a) * (r - 1)), warn ? AMB : GRN);
    px(o, cx, cy, warn ? AMB : GRN);
}

static void sonar(uint16_t* o, const CockpitSlot& s, float x, float y) {
    const Scene& sc = g_scene;
    fill(o, s.x, s.y, s.w, s.h, BG);
    int cx = s.x + s.w / 2, cy = s.y + s.h / 2, r = (s.w < s.h ? s.w : s.h) / 2 - 1;
    const float RANGE = 60.f, cy_ = cosf(sc.yaw), sy_ = sinf(sc.yaw);
    for (int k = 0; k < 48; k++) { float a = k * 0.1309f; px(o, cx + (int)lroundf(cosf(a) * r), cy + (int)lroundf(sinf(a) * r), DIM); }
    for (int k = 0; k < 24; k++) { float a = k * 0.2618f; px(o, cx + (int)lroundf(cosf(a) * r * 0.5f), cy + (int)lroundf(sinf(a) * r * 0.5f), DIM); }
    for (int t = 0; t < 4; t++) {                                         // the sweep, with its fading trail
        float a = s_sweep - t * 0.12f;
        line(o, cx, cy, cx + (int)lroundf(sinf(a) * r), cy - (int)lroundf(cosf(a) * r), t ? DIM : MID);
    }
    if (sc.sonarAge < 1.2f) {                                             // a ping going out
        float rr = sc.sonarAge / 1.2f * r;
        for (int k = 0; k < 40; k++) { float a = k * 0.157f; px(o, cx + (int)lroundf(cosf(a) * rr), cy + (int)lroundf(sinf(a) * rr), GRN); }
    }
    auto blip = [&](float wx, float wy, uint16_t c, int big) {           // heading up: ahead is up the screen
        float dx = wx - x, dy = wy - y;
        float fwd = dx * cy_ + dy * sy_, right = -dx * sy_ + dy * cy_;
        float d = sqrtf(fwd * fwd + right * right);
        if (d > RANGE) return;
        int bx = cx + (int)lroundf(right / RANGE * r), by = cy - (int)lroundf(fwd / RANGE * r);
        px(o, bx, by, c); if (big) { px(o, bx + 1, by, c); px(o, bx, by + 1, c); px(o, bx + 1, by + 1, c); }
    };
    const School* sch = fieldSchools();
    for (int i = 0; i < SCHOOL_N; i++) if (sch[i].on) blip(sch[i].x, sch[i].y, MID, 0);
    const Critter* cr = fieldCritters();
    for (int i = 0; i < CRIT_N; i++) if (cr[i].on) blip(cr[i].x, cr[i].y, GRN, cr[i].kind == CR_WHALE || cr[i].kind == CR_SHARK);
    if (s_mate) {                                                         // the other pilot: a plum-and-teal diamond (the sub's colours)
        float dx = s_mateX - x, dy = s_mateY - y;
        float fwd = dx * cy_ + dy * sy_, right = -dx * sy_ + dy * cy_, d = sqrtf(fwd * fwd + right * right);
        float k = d > RANGE ? RANGE / d : 1.f;                            // out of range: pinned to the rim, their way
        int bx = cx + (int)lroundf(right * k / RANGE * r), by = cy - (int)lroundf(fwd * k / RANGE * r);
        uint16_t pc = ((int)(s_t * 4.f) & 1) ? core::rgb565(200, 90, 200) : TEAL;
        px(o, bx, by - 1, pc); px(o, bx - 1, by, pc); px(o, bx + 1, by, pc); px(o, bx, by + 1, pc); px(o, bx, by, core::rgb565(255, 255, 255));
    }
    px(o, cx, cy - 1, AMB); px(o, cx - 1, cy + 1, AMB); px(o, cx + 1, cy + 1, AMB);   // you
}

void cockpitFrame(float x, float y, float dt) {
    uint16_t* o = core::overlayBuffer();
    if (!o) return;
    if (!s_on) {                                                         // the classic view: just clear what was drawn
        if (s_full) { core::overlayClear(); s_full = false; }
        else if (s_bx1 >= s_bx0) for (int yy = s_by0; yy <= s_by1; yy++) memset(o + yy * 320 + s_bx0, 0, (size_t)(s_bx1 - s_bx0 + 1) * 2);
        s_bx0 = 320; s_by0 = 240; s_bx1 = -1; s_by1 = -1;
        return;
    }
    if (!rowIndex()) return;
    s_t += dt; s_sweep += dt * 3.1416f;
    if (s_full) { restore(o, 0, 0, 319, 239); s_full = false; }
    else if (s_bx1 >= s_bx0) restore(o, s_bx0, s_by0, s_bx1, s_by1);   // where effects were last frame
    s_bx0 = 320; s_by0 = 240; s_bx1 = -1; s_by1 = -1;
    const Scene& sc = g_scene;
    const HudInfo& hd = g_hud;
    char b[12];
    // the screens
    sonar(o, COCKPIT_SLOT[13], x, y);
    {   const CockpitSlot& s = COCKPIT_SLOT[14];                         // depth, and the floor below
        fill(o, s.x, s.y, s.w, s.h, BG);
        snprintf(b, sizeof b, "%d", (int)(sc.depth + 0.5f));
        int k = textW(b, 2) + 5 <= s.w - 2 ? 2 : 1;                     // (four figures: smaller)
        int dx = s.x + s.w - 6 - textW(b, k);
        text(o, dx, s.y + 1, b, sc.depth > 200.f ? AMB : GRN, k);
        text(o, s.x + s.w - 4, s.y + 1 + 5 * k - 5, "M", MID, 1);        // metres, on the figures' baseline
        if (sc.altitude < 60.f) { snprintf(b, sizeof b, "F%d", (int)(sc.altitude + 0.5f)); text(o, s.x + 2, s.y + s.h - 5, b, sc.altitude < 3.f ? AMB : MID, 1); }
    }
    {   const CockpitSlot& s = COCKPIT_SLOT[15];                         // knots, and the throttle under them
        fill(o, s.x, s.y, s.w, s.h, BG);
        snprintf(b, sizeof b, "%d", (int)(sc.speed * 1.944f + 0.5f));
        text(o, s.x + (s.w - textW(b, 2)) / 2, s.y + 2, b, GRN, 2);
        int w = (int)(hd.throttle * (s.w - 2));
        fill(o, s.x + 1, s.y + s.h - 3, s.w - 2, 2, DIM);
        fill(o, s.x + 1, s.y + s.h - 3, w, 2, hd.throttle > 0.75f ? AMB : GRN);
    }
    {   const CockpitSlot& s = COCKPIT_SLOT[1];                          // the stalk: where you're headed
        fill(o, s.x, s.y, s.w, s.h, BG);
        static const char* const CARD[4] = {"E", "S", "W", "N"};
        int q = ((int)floorf(sc.yaw / 1.5708f + 0.5f) % 4 + 4) % 4;
        text(o, s.x + (s.w - 3) / 2, s.y + (s.h - 5) / 2, CARD[q], q == 3 ? AMB : GRN, 1);
    }
    // the lamps: the floodlights, the scanner, the sonar's echo
    { const CockpitSlot& s = COCKPIT_SLOT[7];  fill(o, s.x, s.y, s.w, s.h, sc.lights ? AMB : BG); }
    { const CockpitSlot& s = COCKPIT_SLOT[12]; bool reading = hd.scanT > 0.f && hd.scanT < 1.f;
      fill(o, s.x, s.y, s.w, s.h, reading ? (((int)(s_t * 8.f) & 1) ? GRN : DIM) : hd.scanT >= 1.f ? GRN : BG); }
    { const CockpitSlot& s = COCKPIT_SLOT[0];  bool echo = sc.sonarAge < 0.35f;
      uint16_t c = echo ? GRN : (((int)(s_t * 1.5f) & 1) ? DIM : BG);
      int cx = s.x + s.w / 2, cy = s.y + s.h / 2, r = s.w / 2;
      for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r) px(o, cx + i, cy + j, c); }
    // the dials: speed, throttle, depth, the floor, pitch / turn, pressure, the water's warmth, the light
    static const uint8_t DIAL[9] = {2, 3, 4, 5, 6, 8, 9, 10, 11};
    float alt = sc.altitude < 30.f ? sc.altitude / 30.f : 1.f;
    float v[9] = {sc.speed * 1.944f / 12.f, hd.throttle, sc.depth / 300.f, 1.f - alt, 0.5f + sc.pitch / 3.1416f,
                  0.5f + helmTurnRate() * 0.5f, sc.depth / 600.f, 1.f - sc.zone * 0.5f, sc.light};
    bool warn[9] = {false, hd.throttle > 0.75f, sc.depth > 200.f, sc.altitude < 3.f, false, false, sc.depth > 400.f, false, false};
    for (int i = 0; i < 9; i++) dial(o, COCKPIT_SLOT[DIAL[i]], v[i], warn[i]);
    // the throttle slider rides the right-hand frame (the same strip you drag)
    {
        int x0 = 309, y0 = SLIDER_Y0, y1 = SLIDER_Y1, ty = y1 - (int)(hd.throttle * (y1 - y0));
        restore(o, x0 - 3, y0 - 2, x0 + 5, y1 + 2);
        for (int yy = y0; yy <= y1; yy++) { px(o, x0, yy, DIM); px(o, x0 + 2, yy, DIM); }
        for (int yy = ty; yy <= y1; yy++) px(o, x0 + 1, yy, hd.throttle > 0.75f ? AMB : TEAL);
        int cy = (y0 + y1) / 2; px(o, x0 - 1, cy, MID); px(o, x0 + 3, cy, MID);
        for (int xx = x0 - 2; xx <= x0 + 4; xx++) { px(o, xx, ty, core::rgb565(230, 250, 245)); px(o, xx, ty + 1, DIM); }
    }
}

}  // namespace sea
