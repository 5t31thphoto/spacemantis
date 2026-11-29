#pragma once
// ============================================================
//  The two transporter beams, one look for every world that draws them.
//   the pilot's beam: teal, crackling with green (#00ff00) plasma arcs
//   the sub's beam:   plum (#5D005D and brighter), full of teal (#007373 and brighter) sparkles
//  Space draws them on its canvas, the planet and the sea on the overlay; the plasma is drawn
//  through a plot callback so all three share it.
// ============================================================
#include <stdint.h>

namespace core {

struct BeamLook {
  uint16_t outer, mid, inner, core;   // the column, edge to centre
  uint16_t wash;                       // what the glass dissolves to around it
  uint16_t spark[3];                   // the motes riding it (dim, mid, bright)
};
const BeamLook &beamLook(bool sub);

typedef void (*PlotFn)(int x, int y, uint16_t c, void *ctx);
// Green plasma crackling off a vertical beam at cx between top and bot, halfW from its centre to its edge.
// Arcs flicker: each lives a few frames, jags outward from the column and dies. scale 1 = the small beam in
// the sky; 2-3 = riding inside it. Never more than n arcs at once.
void plasmaArcs(int cx, int top, int bot, int halfW, float t, uint32_t seed, int n, float scale, PlotFn plot, void *ctx);

}  // namespace core
