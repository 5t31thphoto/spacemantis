// ============================================================
//  Worlds you can go down to. (Part of main.cpp: it flies the same ship.)
//  A terrestrial world is a MantisPlanet surface; an ocean world, a Seadiver dive. Each is made from its seed
//  by a recipe (core/recipe.h) that colours it from orbit exactly as it will be on the ground.
//    PROBE (from orbit): names the kind of world, logs it in the pilot's logbook, pays exploration data.
//    EXCURSION (fly on in): the ship takes you the rest of the way down.
//    ...or keep flying it yourself, lower and lower, until the surface is right there.
//  Then the transition: the camera pulls back to the ship skimming low over the curve of the world, and the
//  teal transporter beam takes you down (on an ocean world the sub drops away on a plum beam full of cyan sparks);
//  the camera tips down the beam and rides it: inside the light, the sky thickening and the clouds rushing up past,
//  the ground coming up white. Coming back up is the same ride the other way, out of the sky into the stars.
// ============================================================

static const float WORLD_INNER = 0.7f;    // fly closer than this (x radius above the surface): EXCURSION
static const float WORLD_SURFACE = 0.06f; // ...and this close, you're down
static const float TRANSIT_LEN = 5.8f;    // seconds of the beam-down scene
static const float RISE_LEN = 1.9f;       // ...and of the ride back up

static float worldSurfaceDist(const Obj &o) { return surfaceDist(o); }

// ---------------- probe ----------------
static void probeWorld(Obj &o, bool quiet) {
  const core::Recipe &r = worldRecipe(o);
  o.done = true;
  bool first = core::logWorld(o.name, r.typeName, o.seed, r.kind, r.life, r.land, r.sea, r.probeValue);
  if (quiet) return;
  char b[112];
  bool vowel = strchr("AEIOU", r.typeName[0]) != nullptr;
  snprintf(b, sizeof(b), "PROBE: %s IS %s %s%s", o.name, vowel ? "AN" : "A", r.typeName, r.kind == core::WK_OCEAN ? "" : " WORLD");
  setBanner(b, 3400);
  if (first) snprintf(b, sizeof(b), "%s LIFE %s. +%dcr DATA", r.blurb, core::lifeWord(r.life), (int)r.probeValue);
  else snprintf(b, sizeof(b), "%s ALREADY IN THE LOG.", r.blurb);
  noteBanner(b, 3600);
  if (first) {
    char jb[72]; snprintf(jb, sizeof(jb), "Probed %s: %s. Life %s.", o.name, r.typeName, core::lifeWord(r.life));
    sm::journalAdd(jb);
    sm::grantXp(sm::CR_WANDERER, 8);
  }
  hx::swell(0.4f, 0.12f, 0.5f);
  spaceSfx(sm::SSFX_PROBE);
  saveAll();
}

// ---------------- excursion: the autopilot and the descent ----------------
enum Descent : uint8_t { DS_NONE = 0, DS_AUTO, DS_TRANSIT, DS_RISE };
static uint8_t descent = DS_NONE;
static int descentObj = -1;
static float transitT = 0.f;
static float returnFx = 0.f;             // the beam's afterglow when you come back up
static uint8_t returnKind = 0;
static float transitShipX = 40.f;
static int riseObj = -1;
static void returnFromWorld();

static bool descending() { return descent != DS_NONE; }

static void beginTransit(int idx) {
  Obj &b = objs[idx];
  if (!b.done) probeWorld(b, true);
  descent = DS_TRANSIT; descentObj = idx; transitT = 0.f;
  target = idx;
  hx::swell(0.5f, 0.3f, 0.8f);
  spaceSfx(b.bodyType == BT_OCEAN ? sm::SSFX_SUBDROP : sm::SSFX_BEAMDOWN);
  saveAll();                              // the session, in case the trip down is the last thing this battery does
}

static void beginExcursion(int idx) {
  if (idx < 0 || !isWorld(objs[idx])) return;
  descent = DS_AUTO; descentObj = idx;
  autoNav = false; orbitObj = -1; dockTarget = -1;
  setBanner("EXCURSION - TAKING HER DOWN", 2000);
  hx::swell(0.35f, 0.2f, 0.4f);
}

// The autopilot: nose to the world's heart, and down, easing off as the ground comes up.
static void descentStep() {
  if (descentObj < 0 || objs[descentObj].kind != K_BODY) { descent = DS_NONE; return; }
  Obj &b = objs[descentObj];
  V3 c = shipB.toLocal(b.p - shipPos);
  float k = 1.4f * dt;
  shipB.yaw(clampf(atan2f(c.x, c.z), -k, k));
  shipB.pitch(clampf(-atan2f(c.y, c.z), -k, k));
  shipB.fix();
}
static float descentSpeed() {
  if (descentObj < 0) return 0.f;
  const Obj &b = objs[descentObj];
  return clampf(worldSurfaceDist(b) * 0.7f, cruiseSpeed(), cruiseSpeed() * 6.f);
}

// Nothing you have to fly through may sit inside a world you can land on (the lanes would lead you down into it):
// gates and portals that dream up inside one are lifted clear of it.
static void keepLanesClear() {
  if (layer != 0) return;
  for (int i = 0; i < MAX_OBJ; i++) {
    const Obj &w = objs[i];
    if (!isWorld(w)) continue;
    for (int k = 0; k < MAX_OBJ; k++) {
      Obj &g = objs[k];
      if (g.kind != K_GATE && g.kind != K_PORTAL) continue;
      V3 d = g.p - w.p;
      float l = len(d), clear = w.radius * (1.f + WORLD_INNER * 0.5f) + g.radius * 2.f;
      if (l < clear) g.p = w.p + (l > 1.f ? d * (1.f / l) : V3{0, 1, 0}) * clear;
    }
  }
}

// Flying it yourself: low enough, and you're down. (The atmosphere doesn't fight a world you can land on.)
static bool inTheater();
static int s_autoLocked = -1;      // the world last locked automatically (once per approach)
static void checkDescent() {
  keepLanesClear();
  if (layer != 0 || descent == DS_TRANSIT) return;
  // approaching a world locks onto it (so PROBE is right there); flying into one always does (EXCURSION)
  for (int i = 0; i < MAX_OBJ; i++) {
    const Obj &o = objs[i];
    if (!isWorld(o) || inTheater()) continue;
    float sd = worldSurfaceDist(o);
    bool near = sd < o.radius * 1.8f, inner = sd < o.radius * WORLD_INNER;
    if (!near) { if (s_autoLocked == i) s_autoLocked = -1; continue; }
    if ((target < 0 && s_autoLocked != i) || (inner && target != i && s_autoLocked != i + 100)) {
      target = i; s_autoLocked = inner ? i + 100 : i;
      hx::pop(0.2f, 0.015f);
    }
  }
  for (int i = 0; i < MAX_OBJ; i++) {
    const Obj &o = objs[i];
    if (!isWorld(o)) continue;
    if (worldSurfaceDist(o) < o.radius * WORLD_SURFACE) { beginTransit(i); return; }
  }
}

// ---------------- the beam-down scene ----------------
// The world seen side-on from low orbit: a great curve of it across the bottom of the screen.
static void drawWorldLimb(const Obj &b, const core::Recipe &r, float cx, float cy, float Rp, float spin) {
  int bs = 4;
  int y0 = (int)clampf(cy - Rp, 0, H);
  for (int y = y0; y < H; y += bs) {
    float ny = -(y + bs * 0.5f - cy) / Rp;
    for (int x = 0; x < W; x += bs) {
      float nx = (x + bs * 0.5f - cx) / Rp;
      float q = 1.f - nx * nx - ny * ny;
      if (q <= 0) continue;
      float nz = -sqrtf(q);
      float lit = clampf(-0.55f * nx + 0.6f * ny - 0.58f * nz, 0.f, 1.f);
      V3 nw = {nx * cosf(spin) - nz * sinf(spin), 0.35f * ny, nx * sinf(spin) + nz * cosf(spin)};   // the equator: the poles stay off-screen
      int cr, cg, cb;
      worldSurfaceColour(b, r, nw, lit, q, cr, cg, cb);
      cv.fillRect(x, y, bs, bs, rgb(cr, cg, cb));
    }
  }
  // the atmosphere: a soft band over the limb
  uint16_t atmo = rgb(r.atmo[0], r.atmo[1], r.atmo[2]);
  for (int i = 1; i <= 7; i++) cv.drawCircle((int)cx, (int)cy, (int)Rp + i, shade(atmo, 0.9f - i * 0.11f));
}

// A side view of the sub (the ocean worlds): a little yellow-bellied capsule with a sail.
// The sub (the user's art, core/sub_art.h): its side view, facing right, about 30*s pixels long.
static void drawSubSprite(int cx, int cy, float s) {
  const core::SubFrame &f = core::SUB_FRAMES[core::SUB_SIDE];
  int iw = (int)(30 * s), ih = iw * f.h / f.w, x0 = cx - iw / 2, y0 = cy - ih / 2;
  if (iw < 2 || f.w > 128) return;
  uint8_t row[128];
  const uint8_t *p = core::SUB_RLE + f.at;
  int have = -1;                                   // the art row in `row` (rows are decoded in order, as they're reached)
  for (int j = 0; j < ih; j++) {
    int v = j * f.h / ih;
    while (have < v) {
      for (int x = 0; x < f.w;) {
        uint8_t b = *p++;
        if (b & 0x80) { int n = (b & 0x7F) + 1; memset(row + x, 0, n); x += n; }
        else { int n = b + 1; memcpy(row + x, p, n); p += n; x += n; }
      }
      have++;
    }
    for (int i = 0; i < iw; i++) { uint8_t k = row[i * f.w / iw]; if (k) cv.drawPixel(x0 + i, y0 + j, core::SUB_PAL[k - 1]); }
  }
}

static void drawShipSide(int cx, int cy, float wpx, bool flip) {
  uint8_t t = sm::sheet().activeShip;
  const ShipArt *a = nullptr;
  int aw = SHIP_ART_W, ah = SHIP_ART_H;
  if (t != sm::SHIP_MANTIS) { a = t == sm::SHIP_FALCOR ? &SHIP_FALCOR_get() : t == sm::SHIP_HONEYBEE ? &SHIP_HONEYBEE_get() : t == sm::SHIP_MALTESE ? &SHIP_MALTESE_get() : &SHIP_GHOST_get(); aw = a->w; ah = a->h; }
  int iw = (int)wpx, ih = iw * ah / aw, x0 = cx - iw / 2, y0 = cy - ih / 2;
  for (int j = 0; j < ih; j++) for (int i = 0; i < iw; i++) {
    int u = (flip ? iw - 1 - i : i) * aw / iw, v = j * ah / ih;
    uint16_t c = a ? (a->px[v * aw + u] ? a->pal[a->px[v * aw + u]] : 0) : SHIP_ART[v * SHIP_ART_W + u];
    if (c) cv.drawPixel(x0 + i, y0 + j, c);
  }
}

static void cvPlot(int x, int y, uint16_t c, void *) { cv.drawPixel(x, y, c); }

// An ordered dissolve of the whole glass toward one colour (k 0..1): the beam's light taking over.
static void glassDissolve(float k, uint16_t c) {
  int lvl = (int)(k * 16.f);
  if (lvl <= 0) return;
  if (lvl >= 16) { cv.fillSprite(c); return; }
  static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  for (int y = 0; y < H; y += 2) for (int x = 0; x < W; x += 2)
    if (BAYER[((y >> 1) & 3) * 4 + ((x >> 1) & 3)] < lvl) cv.fillRect(x, y, 2, 2, c);
}


// Riding the beam: inside the light with the pilot (or the sub), the sky going by. u is how far down (0 orbit,
// 1 the ground); up = the ride back, the world falling away beneath and the stars coming out.
static void drawBeamRide(const Obj &b, const core::Recipe &r, bool ocean, float u, float T, bool up) {
  const float dir = up ? -1.f : 1.f;     // going down, everything rushes up past you
  uint16_t space = rgb(1, 2, 5);
  uint16_t atmo = rgb(r.atmo[0], r.atmo[1], r.atmo[2]);
  uint16_t ground = ocean ? rgb(r.sea[0], r.sea[1], r.sea[2]) : rgb(r.land[0], r.land[1], r.land[2]);
  uint16_t cloud = rgb(r.cloud[0], r.cloud[1], r.cloud[2]);
  // the sky: black thinning into the world's air, its ground showing far below
  float air = clampf(u * 1.7f, 0.f, 1.f), low = clampf((u - 0.45f) * 1.8f, 0.f, 1.f);
  for (int y = 0; y < H; y += 4) {
    float fy = (float)y / H;
    uint16_t c = mix565(space, atmo, air * (0.55f + 0.45f * fy));
    c = mix565(c, ground, low * fy * fy * 0.85f);
    cv.fillRect(0, y, W, 4, c);
  }
  // stars streaking by (high up), then the clouds rushing past
  float starK = clampf(1.f - u * 3.f, 0.f, 1.f);
  uint32_t h = b.seed ^ 0x5bd1e995u;
  for (int i = 0; i < 46 && starK > 0.f; i++) {
    h = h * 1664525u + 1013904223u;
    float spd = 120.f + (h & 127);
    int x = (int)((h >> 8) % W), y = (int)(fmodf((float)((h >> 16) % 300) - dir * T * spd + 3000.f, (float)H + 20.f)) - 10;
    cv.fillRect(x, y, 1, 3 + (int)(spd / 60.f), shade(rgb(190, 200, 230), starK));
  }
  float cloudK = clampf((u - 0.12f) * 3.f, 0.f, 1.f) * clampf((0.96f - u) * 5.f, 0.f, 1.f) * (0.35f + r.cloudCover);
  for (int i = 0; i < 26 && cloudK > 0.02f; i++) {
    h = h * 1664525u + 1013904223u;
    float spd = 140.f + (h & 255) * 1.3f;      // the near ones go by faster (and bigger)
    int wpx = 24 + (int)(spd * 0.22f);
    int x = (int)((h >> 9) % (W + 60)) - 30;
    int y = (int)(fmodf((float)((h >> 17) % 400) - dir * T * spd + 4000.f, (float)H + 60.f)) - 30;
    float bg = (float)y / H;
    uint16_t c = mix565(mix565(space, atmo, air * (0.55f + 0.45f * bg)), cloud, clampf(cloudK, 0.f, 0.9f));
    cv.fillRect(x, y, wpx, 4, c);
    cv.fillRect(x + wpx / 5, y - 3, wpx * 3 / 5, 3, c);
    cv.fillRect(x + wpx / 3, y + 4, wpx / 2, 2, c);
  }
  // the beam itself, wide around you, its edges alive
  const core::BeamLook &L = core::beamLook(ocean);
  uint16_t outer = L.outer, mid = L.mid, inner = L.inner, core = L.core;
  float wb = 44.f + 5.f * sinf(T * 7.f);
  for (int y = 0; y < H; y += 4) {
    float wob = sinf(y * 0.06f + dir * T * 13.f) * 4.f + sinf(y * 0.17f - T * 5.f) * 2.f;
    int w0 = (int)(wb + wob), w1 = (int)(wb * 0.66f + wob * 0.7f), w2 = (int)(wb * 0.34f + wob * 0.4f), w3 = 3 + (int)(wob * 0.2f);
    for (int x = 160 - w0 - 6; x < 160 + w0 + 6; x += 2) if (((x >> 1) + (y >> 2)) & 1) cv.fillRect(x, y, 2, 4, outer);   // the glow
    cv.fillRect(160 - w0, y, w0 * 2, 4, outer);
    cv.fillRect(160 - w1, y, w1 * 2, 4, mid);
    cv.fillRect(160 - w2, y, w2 * 2, 4, inner);
    cv.fillRect(160 - w3, y, w3 * 2, 4, core);
  }
  // sparks riding with you (you pass the slow ones)
  for (int k = 0; k < 44; k++) {
    float spd = 90.f + (k * 37) % 170;
    int x = 160 + (int)(sinf(k * 2.3f) * wb * 0.95f + sinf(T * 4.f + k) * 3.f);
    int y = (int)(fmodf(k * 53.f - dir * T * spd + 4000.f, (float)H + 20.f)) - 10;
    cv.fillRect(x, y, ocean ? 2 : 1, 2 + (int)(spd / 70.f), L.spark[k % 3]);
  }
  if (!ocean) core::plasmaArcs(160, 0, H, (int)wb, T, b.seed, 8, 1.8f, cvPlot, nullptr);   // the pilot's beam crackles
  // and who's riding it: the pilot, a soft bob in the light (or the sub, riding its own beam)
  float bob = sinf(T * 3.1f) * 3.f;
  if (ocean) drawSubSprite(160, 120 + (int)bob, 2.6f);
  else {
    const int dw = 40, dh = dw * PILOT_HELMET_H / PILOT_HELMET_W;
    int x0 = 160 - dw / 2, y0 = 120 - dh / 2 + (int)bob;
    for (int j = 0; j < dh; j++) for (int i = 0; i < dw; i++) {
      uint16_t c = PILOT_HELMET[(j * PILOT_HELMET_H / dh) * PILOT_HELMET_W + i * PILOT_HELMET_W / dw];
      if (c) cv.drawPixel(x0 + i, y0 + j, mix565(c, inner, 0.25f));   // lit by the beam
    }
  }
}

static void drawTransit() {
  const Obj &b = objs[descentObj];
  const core::Recipe &r = worldRecipe(b);
  bool ocean = b.bodyType == BT_OCEAN;
  float T = transitT;
  const float RIDE_AT = 3.25f, RIDE_IN = 0.45f, FADE_AT = TRANSIT_LEN - 0.65f;
  const core::BeamLook &L = core::beamLook(ocean);
  uint16_t beamLight = L.inner;
  if (T >= RIDE_AT + RIDE_IN) {   // riding the beam down
    drawBeamRide(b, r, ocean, clampf((T - RIDE_AT) / (FADE_AT - RIDE_AT), 0.f, 1.f), T, false);
  } else {
    cv.fillSprite(rgb(1, 2, 5));
    // stars that drift with the orbit
    uint32_t h = b.seed;
    for (int i = 0; i < 70; i++) {
      h = h * 1664525u + 1013904223u;
      int x = (int)((h >> 8) % W), y = (int)((h >> 20) % 160);
      x = (int)(x - T * 6.f + W) % W;
      cv.drawPixel(x, y, (h & 7) ? rgb(150, 160, 190) : rgb(255, 245, 220));
    }
    // pull back to low orbit, then tip down and follow the beam
    float follow = clampf((T - 2.3f) / 1.1f, 0.f, 1.f);
    float ease = follow * follow * (3.f - 2.f * follow);
    float pull = clampf(T / 0.8f, 0.f, 1.f);
    float Rp = 560.f * (1.f + (1.f - pull) * 2.f) * (1.f + ease * 3.f);
    float limbY = 160.f - ease * 150.f + (1.f - pull) * -60.f;
    drawWorldLimb(b, r, 160.f, limbY + Rp, Rp, T * 0.05f + (float)(b.seed & 255) * 0.02f);
    // the ship, skimming low over the curve (it drifts to the middle as the camera tips down its beam)
    float shipX = 60.f + T * 30.f;
    shipX += (160.f - shipX) * ease;
    float shipY = limbY - 56.f - ease * 170.f + sinf(T * 2.f) * 2.f;
    transitShipX = shipX;
    float beamOn = clampf((T - 1.0f) / 0.25f, 0.f, 1.f);
    if (beamOn > 0.f) {
      float beamTop = fmaxf(shipY + 14.f, 0.f), beamBot = (float)H;   // the beam stays in shot when the ship leaves it
      uint16_t outer = L.outer;
      float wob = 1.f + 0.25f * sinf(T * 17.f);
      float grow = 1.f + ease * 3.5f;                                   // nearer as the camera dives along it
      int wO = (int)(9 * beamOn * wob * grow), wI = (int)(4 * beamOn * wob * grow);
      cv.fillRect((int)shipX - wO, (int)beamTop, wO * 2, (int)(beamBot - beamTop), outer);
      cv.fillRect((int)shipX - wI, (int)beamTop, wI * 2, (int)(beamBot - beamTop), beamLight);
      for (int k = 0; k < 18; k++) {   // sparkles riding the beam down
        float u = fmodf(T * 0.9f + k * 0.0557f, 1.f);
        int sx = (int)shipX + (int)(sinf(k * 2.1f + T * 5.f) * wO * 1.2f), sy = (int)(beamTop + u * (beamBot - beamTop));
        cv.drawPixel(sx, sy, L.spark[1 + (k & 1)]);
        if (k & 1) cv.drawPixel(sx + 1, sy, L.spark[0]);
      }
      if (!ocean) core::plasmaArcs((int)shipX, (int)beamTop, H, wO, T, b.seed, 4, 1.f + ease * 1.5f, cvPlot, nullptr);
      if (ocean) {   // the sub drops away down the beam
        float u = clampf((T - 1.2f) / 1.8f, 0.f, 1.f);
        drawSubSprite((int)shipX, (int)(beamTop + 14.f + u * (H - beamTop - 10.f) * (1.f - ease * 0.5f)), 1.4f + ease * 2.f);
      }
    }
    if (shipY > -60.f) drawShipSide((int)shipX, (int)shipY, 104.f, false);
    // into the light: the camera goes into the beam
    if (T > RIDE_AT) glassDissolve((T - RIDE_AT) / RIDE_IN, beamLight);
  }
  // and the ground comes up white: the world below
  float fade = clampf((T - FADE_AT) / (TRANSIT_LEN - FADE_AT), 0.f, 1.f);
  if (fade > 0.f) glassDissolve(fade, fade > 0.8f ? rgb(240, 255, 252) : (ocean ? L.inner : rgb(190, 250, 242)));
  if (T < 2.4f) {
    char b2[48]; snprintf(b2, sizeof(b2), ocean ? "DEPLOYING SUB: %s" : "BEAMING DOWN: %s", b.name);
    cv.setTextColor(rgb(200, 240, 240)); cv.setTextSize(1);
    cv.setCursor(160 - (int)strlen(b2) * 3, 12); cv.print(b2);
  }
}

static void transitTick() {
  transitT += dt;
  hx::hum(hx::HUM_BEAM, transitT > 1.f ? 0.3f : 0.1f, 6.f, 0.2f);
  if (transitT < TRANSIT_LEN) return;
  // down we go: hand the world its ticket
  const Obj &b = objs[descentObj];
  core::Ticket &tk = core::g_ticket;
  memset(&tk, 0, sizeof(tk));
  tk.to = b.bodyType == BT_OCEAN ? core::W_SEA : core::W_PLANET;
  tk.recipe = worldRecipe(b);
  asciiCopy(tk.worldName, sizeof(tk.worldName), b.name);
  {   // the ship's side view: it comes back down for you
    uint8_t st = sm::sheet().activeShip;
    if (st == sm::SHIP_MANTIS) tk.ship = core::Sprite{(uint16_t)SHIP_ART_W, (uint16_t)SHIP_ART_H, nullptr, nullptr, SHIP_ART};
    else { const ShipArt *a = st == sm::SHIP_FALCOR ? &SHIP_FALCOR_get() : st == sm::SHIP_HONEYBEE ? &SHIP_HONEYBEE_get() : st == sm::SHIP_MALTESE ? &SHIP_MALTESE_get() : &SHIP_GHOST_get();
           tk.ship = core::Sprite{a->w, a->h, a->pal, a->px, nullptr}; }
  }
  tk.worldKey = b.seed;
  tk.duo = inMeeting ? 1 : 0;
  { char jb[72]; snprintf(jb, sizeof(jb), b.bodyType == BT_OCEAN ? "Took the sub down into %s." : "Beamed down to %s.", b.name); sm::journalAdd(jb); }
  saveAll();
  if (!core::worldDirector()) { returnFromWorld(); return; }   // SpaceMantis on its own: there is no world down there
  core::worldGo(tk.to);
}

// ---------------- coming back up ----------------
static void returnFromWorld() {
  const core::Ticket &tk = core::g_ticket;
  descent = DS_NONE; transitT = 0.f;
  throttleT = 0.5f;                       // back at cruise, whatever the slider was doing on the way down
  int bi = descentObj;
  if (bi < 0 || objs[bi].kind != K_BODY || objs[bi].seed != tk.worldKey)
    for (int i = 0; i < MAX_OBJ; i++) if (objs[i].kind == K_BODY && objs[i].seed == tk.worldKey) bi = i;
  if (bi >= 0 && objs[bi].kind == K_BODY) {   // high above it again, looking out at the sky
    Obj &b = objs[bi];
    V3 out = norm(norm(shipPos - b.p) + sunDir * 1.3f);   // up on the day side, so you can see where you've been
    shipPos = b.p + out * (b.radius * (1.f + WORLD_INNER + 0.15f));
    prevShipPos = shipPos;
    V3 along = norm(cross(out, shipB.r));                           // skimming along the world, its curve below you
    if (len(cross(out, shipB.r)) < 0.1f) along = norm(cross(out, V3{0, 1, 0}));
    shipB = Basis::facing(norm(along - out), out);   // nose 45 down: the world's curve fills the bottom of the glass,
    target = bi;                                    // and a hands-off pilot skims past it (closest ~0.3R up) rather than in
    if (core::worldDirector()) { descent = DS_RISE; riseObj = bi; transitT = 0.f; }   // the ride up comes first
  }
  shipSpeed = 0.f; rateYaw = ratePitch = rateRoll = 0.f;
  for (auto &o : objs) if (o.kind != K_NONE) o.prevSide = dot(shipPos - o.p, o.o.f);
  descentObj = -1;
  returnKind = tk.to == core::W_SEA ? 1 : 0;
  returnFx = descent == DS_RISE ? 0.f : 1.f;
  // the haul: specimens into the hold (the data is already safe in the logbook)
  const core::Haul &h = tk.haul;
  int stowed = 0, released = 0;
  if (h.fish) { if (sm::haulAdd("alien fish", h.fish, true)) stowed += h.fish; else released += h.fish; }
  if (h.bugs) { if (sm::haulAdd("alien insects", h.bugs, true)) stowed += h.bugs; else released += h.bugs; }
  char b[112];
  if (stowed || h.species) snprintf(b, sizeof(b), "BACK ABOARD | %d SPECIES LOGGED | %d SPECIMENS STOWED", (int)h.species, stowed);
  else snprintf(b, sizeof(b), "BACK ABOARD. %s FALLS AWAY BELOW.", tk.worldName);
  int riseMs = descent == DS_RISE ? (int)(RISE_LEN * 1000.f) : 0;   // (the banners wait out the ride up)
  setBanner(b, 3200 + riseMs);
  if (released) noteBanner("HOLD FULL - SOME SPECIMENS WERE RELEASED", 2600 + riseMs);
  else if (core::logbook().data) { snprintf(b, sizeof(b), "EXPLORATION DATA: %dcr - SELL AT ANY BOARD", (int)core::logbook().data); noteBanner(b, 3000 + riseMs); }
  { char jb[72]; snprintf(jb, sizeof(jb), "Back from %s. %d species logged, %d specimens.", tk.worldName, (int)h.species, stowed); sm::journalAdd(jb); }
  hx::swell(0.45f, 0.08f, 0.6f);
  spaceSfx(sm::SSFX_BEAMUP);
  saveAll();
}

// The other pilot, down on a world (signals): their ship waits in low orbit with its beam down to the ground.
static void drawPeerBeam() {
  if (!inMeeting || remoteIdx < 0 || !peerAway()) return;
  const Obj &rs = objs[remoteIdx];
  int wi = nearestWorldTo(rs.p);
  if (wi < 0) return;
  const Obj &w = objs[wi];
  const core::BeamLook &L = core::beamLook(w.bodyType == BT_OCEAN);
  V3 foot = w.p + norm(rs.p - w.p) * w.radius;
  const int N = 48;
  for (int i = 0; i <= N; i++) {
    float u = (float)i / N, x, y, z;
    if (!project(lerp3(rs.p, foot, u), x, y, z)) continue;
    int hw = (int)clampf(2.2f * FOCAL / z, 1.f, 9.f);
    cv.fillRect((int)x - hw, (int)y - hw, hw * 2, hw * 2, L.outer);
    if (hw > 1) cv.fillRect((int)x - hw / 2, (int)y - hw / 2, hw, hw, L.inner);
  }
  for (int k = 0; k < 8; k++) {   // its sparkles (or its plasma) running down it
    float u = fmodf(tNow * 0.6f + k * 0.125f, 1.f), x, y, z;
    if (!project(lerp3(rs.p, foot, u), x, y, z)) continue;
    cv.fillRect((int)x - 1, (int)y - 1, 2, 2, w.bodyType == BT_OCEAN ? L.spark[k % 3] : ((k & 1) ? rgb(0, 255, 0) : L.spark[2]));
  }
  float x, y, z;   // and a halo on the ship itself, readable from any side (the beam can point straight away from you)
  if (project(rs.p, x, y, z)) {
    int r = 7 + (int)(3.f * sinf(tNow * 4.f));
    cv.drawCircle((int)x, (int)y, r, L.inner);
    cv.drawCircle((int)x, (int)y, r + 3, L.outer);
  }
}

// The ride up: out of the sky on the beam, the stars coming out, then the glass clears onto space.
static void riseTick() {
  transitT += dt;
  hx::hum(hx::HUM_BEAM, 0.3f * (1.f - transitT / RISE_LEN), 6.f, 0.2f);
  if (transitT < RISE_LEN && riseObj >= 0 && objs[riseObj].kind == K_BODY) return;
  descent = DS_NONE; transitT = 0.f; riseObj = -1;
  returnFx = 1.f;
}
static void drawRise() {
  const Obj &b = objs[riseObj];
  bool ocean = b.bodyType == BT_OCEAN;
  float T = transitT, u = clampf(T / RISE_LEN, 0.f, 1.f);
  drawBeamRide(b, worldRecipe(b), ocean, 1.f - u, T, true);
  if (u < 0.25f) glassDissolve(1.f - u / 0.25f, rgb(240, 255, 252));     // out of the white you left in
  if (u > 0.8f) glassDissolve((u - 0.8f) / 0.2f, core::beamLook(ocean).inner);
}

static void drawReturnFx() {
  if (returnFx <= 0.f) return;
  float k = returnFx;
  uint16_t c = core::beamLook(returnKind != 0).inner;
  if (k > 0.75f) {   // the last of the beam, fading off the glass
    float u = (k - 0.75f) / 0.25f;
    glassDissolve(u, c);
  }
  for (int i = 0; i < 4; i++) cv.drawCircle(160, 120, (int)((1.f - k) * 220.f) + i * 7, shade(c, k));
  if (returnKind) for (int s = 0; s < 14; s++) cv.drawPixel((int)(160 + sinf(s * 2.4f + tNow) * (1.f - k) * 150.f), (int)(120 + cosf(s * 1.7f) * (1.f - k) * 110.f), core::beamLook(true).spark[2]);
}
