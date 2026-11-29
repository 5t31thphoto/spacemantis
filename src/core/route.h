#pragma once
// The route every dreamt world is laid out along: the distance you travel is cut into biome segments (a few
// hundred metres each), dreamt a little ahead of you. Hold one heading through two biomes and well into a third,
// and the next one becomes that compass direction's special biome. Each world supplies its biomes and how it picks
// the ordinary ones; the planner, the heading streak and the blending of one biome into the next are shared.
#include <stdint.h>
#include <math.h>
#include "noise.h"
#include "mem.h"

namespace core {

struct Route;
struct RouteCfg {
    uint32_t salt;                 // mixed into the world seed
    float firstBack;               // the first biome began this far behind the start
    float segBase, segVar;         // segment length: base + up to var metres
    uint8_t ordinaryN;             // biome ids below this are ordinary; the rest are specials
    float specialFrom, specialTo;  // how far into the third biome the special can still be dreamt
    uint8_t special[8];            // the special for each octant (0 = east, growing toward the south); 255: none
    uint8_t (*first)(uint32_t seed);                                    // the first biome
    uint8_t (*pick)(const Route& r, int i, int octant, uint8_t avoid);  // an ordinary biome for segment i (avoid: the one before)
    // How strictly a heading must be held to count (each world can tune these):
    //   straightMin: how straight the path through a biome must be: the distance made good over the distance
    //                walked (1 = a ruler-straight line; 0.45 allows a fair amount of weaving)
    //   headingSlack: how far the next biome's heading may swing from the last and still continue the streak, in
    //                45-degree compass octants either way (1 = within 45 degrees; 2 = within 90)
    float straightMin = 0.45f;
    int headingSlack = 1;
};

struct Route {
    static constexpr int MAXSEG = 512;
    const RouteCfg* cfg = nullptr;
    uint32_t seed = 1, gen = 1;
    float* start = nullptr;        // MAXSEG + 1 (the world's heap)
    uint8_t biome[MAXSEG];
    int cur = 0;
    float hx = 0.f, hy = 0.f, hlen = 0.f;     // heading accumulated through the current biome
    int streak = 0, streakOct = -1;

    static inline float hashf01(uint32_t x) { return (hash32(x) >> 8) * (1.f / 16777216.f); }
    void ram() { worldArray(start, MAXSEG + 1, true); }
    void init(const RouteCfg& c, uint32_t worldSeed, float distance) {
        cfg = &c;
        seed = hash32(worldSeed ^ c.salt);
        start[0] = distance - c.firstBack;
        for (int i = 0; i < MAXSEG; i++) start[i + 1] = start[i] + c.segBase + hashf01(seed + (uint32_t)i * 7919u) * c.segVar;
        biome[0] = c.first(seed);
        for (int i = 1; i < MAXSEG; i++) biome[i] = c.pick(*this, i, -1, biome[i - 1]);
        cur = 0;
        hx = hy = hlen = 0.f;
        streak = 0; streakOct = -1;
    }
    int segAt(float D) const {
        int i = cur;
        while (i > 0 && D < start[i]) i--;
        while (i < MAXSEG - 1 && D >= start[i + 1]) i++;
        return i;
    }
    float into(float D) const { return (D - start[cur]) / (start[cur + 1] - start[cur]); }
    float straightness() const { return hlen > 1.f ? sqrtf(hx * hx + hy * hy) / hlen : 0.f; }
    static int octantOf(float x, float y) { return ((int)floorf(atan2f(y, x) / 0.7853982f + 0.5f) % 8 + 8) % 8; }
    bool sameWay(int a, int b) const { int d = ((a - b) % 8 + 8) % 8; if (d > 4) d = 8 - d; return d <= cfg->headingSlack; }
    // Every frame. Returns how many biome borders were crossed (the world can then refine the next pick).
    int update(float distance, float yaw, float moved) {
        if (moved > 0.f) { hx += cosf(yaw) * moved; hy += sinf(yaw) * moved; hlen += moved; }
        int i = segAt(distance);
        // two biomes held on one heading, and still holding it well into the third: the next one is special
        if (streak >= 2 && cur + 1 < MAXSEG && biome[cur + 1] < cfg->ordinaryN && biome[cur] < cfg->ordinaryN) {
            float in = into(distance);
            float straight = straightness();
            if (in > cfg->specialFrom && in < cfg->specialTo && straight > cfg->straightMin) {
                int oct = octantOf(hx, hy);
                uint8_t sp = cfg->special[oct];
                if (sp != 255 && sameWay(oct, streakOct) && biome[cur + 1] != sp) { biome[cur + 1] = sp; gen++; }
            }
        }
        int crossed = 0;
        while (cur < i) {                                     // into the next biome
            float straight = straightness();
            int oct = straight > cfg->straightMin ? octantOf(hx, hy) : -1;
            if (oct >= 0 && (streakOct < 0 || sameWay(oct, streakOct))) { streak++; streakOct = oct; }
            else { streak = oct >= 0 ? 1 : 0; streakOct = oct; }
            cur++;
            if (biome[cur] >= cfg->ordinaryN) { streak = 0; streakOct = -1; }
            gen++;
            if (cur + 1 < MAXSEG) biome[cur + 1] = cfg->pick(*this, cur + 1, streakOct, biome[cur]);
            hx = hy = hlen = 0.f;
            crossed++;
        }
        return crossed;
    }
};

// Near a border every lookup blends two biomes' parameters (a struct of floats). Thousands of lookups a frame land
// on the same few spots, so the last blends are remembered (the blend is quantised to 1/128: invisible).
template <class P> struct BiomeBlend {
    struct Memo { int a, b, q; P p; };
    static constexpr int N = 8;
    Memo* memo = nullptr;          // internal RAM
    int next = 0;
    void reset() {
        if (!memo) worldArray(memo, N, true);   // (the world's)
        if (memo) for (int i = 0; i < N; i++) memo[i].q = -1;
    }
    const P& of(const P* def, uint8_t ba, uint8_t bb, float t) {
        int q = (int)(t * 128.f + 0.5f);
        if (!memo) reset();
        for (int i = 0; i < N; i++) { Memo& m = memo[i]; if (m.q == q && m.a == ba && m.b == bb) return m.p; }
        Memo& m = memo[next];
        next = (next + 1) & (N - 1);
        float tq = q / 128.f;
        m.a = ba; m.b = bb; m.q = q;
        float s = tq * tq * (3.f - 2.f * tq);
        const float* pa = (const float*)&def[ba]; const float* pb = (const float*)&def[bb]; float* po = (float*)&m.p;
        const int n = (int)(sizeof(P) / sizeof(float));
        for (int k = 0; k < n; k++) po[k] = pa[k] + (pb[k] - pa[k]) * s;
        return m.p;
    }
    // the parameters at distance D: one biome, or a blend near a border
    const P& at(const Route& r, const P* def, float D, float blend) {
        int i = r.segAt(D);
        float in = D - r.start[i], left = r.start[i + 1] - D;
        if (left < blend * 0.5f && i + 1 < Route::MAXSEG) return of(def, r.biome[i], r.biome[i + 1], 0.5f - left / blend);   // approaching the border
        if (in < blend * 0.5f && i > 0) return of(def, r.biome[i - 1], r.biome[i], 0.5f + in / blend);                       // just past it
        return def[r.biome[i]];
    }
};

}
