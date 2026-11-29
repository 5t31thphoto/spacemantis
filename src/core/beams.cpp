#include "beams.h"
#include "font.h"
#include "noise.h"
#include <math.h>
#include <stdlib.h>

namespace core {

static BeamLook s_look[2];
static bool s_ready = false;

const BeamLook &beamLook(bool sub) {
  if (!s_ready) {
    s_look[0] = {rgb565(0, 115, 115), rgb565(40, 180, 175), rgb565(110, 235, 225), rgb565(225, 255, 250),
                 rgb565(110, 235, 225), {rgb565(150, 255, 240), rgb565(210, 255, 250), rgb565(240, 255, 252)}};
    // #5D005D and up; its sparkles #007373 and up
    s_look[1] = {rgb565(93, 0, 93), rgb565(124, 18, 124), rgb565(160, 52, 160), rgb565(205, 130, 205),
                 rgb565(124, 18, 124), {rgb565(0, 115, 115), rgb565(0, 170, 165), rgb565(90, 235, 220)}};
    s_ready = true;
  }
  return s_look[sub ? 1 : 0];
}

static void line(int x0, int y0, int x1, int y1, uint16_t c, PlotFn plot, void *ctx) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for (;;) {
    plot(x0, y0, c, ctx);
    if (x0 == x1 && y0 == y1) return;
    int e2 = 2 * e;
    if (e2 >= dy) { e += dy; x0 += sx; }
    if (e2 <= dx) { e += dx; y0 += sy; }
  }
}

void plasmaArcs(int cx, int top, int bot, int halfW, float t, uint32_t seed, int n, float scale, PlotFn plot, void *ctx) {
  if (bot <= top + 4) return;
  const uint16_t hot = rgb565(0, 255, 0), halo = rgb565(0, 120, 0), node = rgb565(190, 255, 190);
  int tick = (int)(t * 24.f);                  // arcs re-strike ~24 times a second
  for (int k = 0; k < n; k++) {
    uint32_t life = (uint32_t)((tick + k * 3) / 3);   // each arc holds for 3 ticks, staggered
    uint32_t h = hash32(seed ^ (life * 0x9E3779B1u) ^ (uint32_t)(k * 0x85EBCA6Bu));
    if ((h & 3) == 0) continue;                // and some ticks there's no arc at all: it flickers
    int side = (h >> 2) & 1 ? 1 : -1;
    int y = top + (int)((h >> 3) % (uint32_t)(bot - top));
    int x = cx + side * (halfW - 1);
    int steps = 3 + (int)((h >> 13) % 4);
    int px = x, py = y;
    uint32_t g = h;
    for (int s = 0; s < steps; s++) {        // jag out from the column, wandering up and down
      g = g * 1664525u + 1013904223u;
      int ox = side * (int)((1 + ((g >> 28) & 3)) * scale + 0.5f);              // short hops out...
      int oy = ((s & 1) ? 1 : -1) * (int)((1 + ((g >> 20) & 3)) * scale + 0.5f);  // ...zigzagging: a bolt, not a streak
      int nx = px + ox, ny = py + oy;
      line(px + side, py, nx + side, ny, halo, plot, ctx);   // a dim fringe beside the bolt
      line(px, py, nx, ny, hot, plot, ctx);
      if (s == 1 && ((g >> 9) & 1)) {        // a fork
        int fx = nx + side * (int)(2 * scale + 0.5f), fy = ny + (int)(((g >> 12) & 1 ? 3 : -3) * scale);
        line(nx, ny, fx, fy, hot, plot, ctx);
      }
      px = nx; py = ny;
    }
    plot(x, y, node, ctx); plot(x, y + 1, node, ctx);   // where it leaves the beam: white-hot
  }
}

}  // namespace core
