// ============================================================
//  How a world looks from orbit (part of main.cpp, before the renderer). Each landable world carries a recipe
//  made from its seed (core/recipe.h); the same recipe colours its surface when you go down.
// ============================================================
static bool isWorld(const Obj &o) { return o.kind == K_BODY && (o.bodyType == BT_ROCKY || o.bodyType == BT_OCEAN); }

struct WorldLook { uint32_t seed; uint8_t kind; core::Recipe r; };
static WorldLook s_looks[3];          // the few worlds in view (recipes are made once, not per pixel)
static uint8_t s_lookNext = 0;
static const core::Recipe &worldRecipe(const Obj &o) {
  uint8_t kind = o.bodyType == BT_OCEAN ? core::WK_OCEAN : core::WK_TERRA;
  for (auto &l : s_looks) if (l.r.kind == kind && l.seed == o.seed) return l.r;
  WorldLook &l = s_looks[s_lookNext];
  s_lookNext = (uint8_t)((s_lookNext + 1) % 3);
  l.seed = o.seed; l.kind = kind;
  core::recipeMake(l.r, kind, o.seed);
  return l.r;
}

// One point of the world's face: continents and seas from a few layered waves over the sphere, ice at the poles,
// slow clouds, the atmosphere thickening at the limb, and the sun glinting off water.
static void worldSurfaceColour(const Obj &b, const core::Recipe &r, V3 nw, float lit, float q, int &cr, int &cg, int &cb) {
  float ux = dot(nw, b.o.r), uy = dot(nw, b.o.u), uz = dot(nw, b.o.f);
  float s1 = (float)(b.seed & 63) * 0.37f, s2 = (float)((b.seed >> 6) & 63) * 0.29f, s3 = (float)((b.seed >> 12) & 63) * 0.41f;
  float h = 0.5f * fsin(2.1f * ux + 1.7f * uy + s1) * fsin(1.9f * uz - 1.3f * ux + s2)
          + 0.3f * fsin(4.3f * uy + 3.1f * uz + s2) * fsin(4.9f * ux - 2.2f * uy + s3)
          + 0.16f * fsin(9.1f * ux + 7.3f * uy - 6.7f * uz + s3);
  float seaT = (r.seaCover - 0.5f) * 1.05f;
  float c[3];
  bool sea = h < seaT;
  if (sea) {
    float deep = clampf((seaT - h) * 2.5f, 0.f, 1.f);
    for (int k = 0; k < 3; k++) c[k] = r.sea[k] * (1.f - 0.35f * deep);
  } else {
    float m = 0.5f + 0.5f * fsin(6.1f * uz + 5.3f * ux + s1 * 2.f);
    for (int k = 0; k < 3; k++) c[k] = r.land[k] + (r.land2[k] - r.land[k]) * m;
    if (h - seaT < 0.04f) for (int k = 0; k < 3; k++) c[k] = c[k] * 0.7f + 230.f * 0.3f * (k == 2 ? 0.8f : 1.f);   // the shore
  }
  if (r.iceCaps > 0.f && fabsf(uy) + 0.06f * fsin(9.f * ux + s2) > 1.f - r.iceCaps) for (int k = 0; k < 3; k++) c[k] = r.ice[k];
  float cl = fsin(3.3f * ux + 2.1f * uz + tNow * 0.03f + s2) * fsin(2.7f * uy - 1.9f * ux + s1) + 0.45f * fsin(7.1f * ux + 5.3f * uy + s3 + tNow * 0.05f);
  float cloud = clampf((cl - (0.75f - 1.5f * r.cloudCover)) * 2.5f, 0.f, 0.85f);
  for (int k = 0; k < 3; k++) c[k] += (r.cloud[k] - c[k]) * cloud;
  float k = clampf(lit, 0.f, 1.f) * 0.92f + 0.07f + 0.08f * clampf(-lit, 0.f, 1.f) * (1.f - q);
  if (sea && cloud < 0.2f && lit > 0.86f) k += (lit - 0.86f) * 3.f;   // the glint
  float rim = (1.f - q) * (1.f - q) * 0.6f;
  cr = (int)(c[0] * k + r.atmo[0] * rim);
  cg = (int)(c[1] * k + r.atmo[1] * rim);
  cb = (int)(c[2] * k + r.atmo[2] * rim);
}

static const char *const WORLD_SUFFIX[8] = {"PRIME", "II", "III", "IV", "V", "VI", "MAJOR", "MINOR"};
