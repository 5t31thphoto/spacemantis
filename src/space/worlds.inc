// ============================================================
//  Worlds you can go down to. (Part of main.cpp: it flies the same ship.)
//  A terrestrial world is a MantisPlanet surface; an ocean world, a Seadiver dive. Each is made from its seed
//  by a recipe (core/recipe.h) that colours it from orbit exactly as it will be on the ground.
//    PROBE (from orbit): names the kind of world, logs it in the pilot's logbook, pays exploration data.
//    EXCURSION (fly on in): the ship takes you the rest of the way down.
//    ...or keep flying it yourself, lower and lower, until the surface is right there.
//  Then the transition: the camera pulls back to the ship skimming low over the curve of the world, and the
//  teal transporter beam takes you down (on an ocean world the sub drops away on a plum beam full of cyan sparks).
// ============================================================

static const float WORLD_INNER = 0.7f;    // fly closer than this (x radius above the surface): EXCURSION
static const float WORLD_SURFACE = 0.06f; // ...and this close, you're down
static const float TRANSIT_LEN = 4.2f;    // seconds of the beam-down scene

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
enum Descent : uint8_t { DS_NONE = 0, DS_AUTO, DS_TRANSIT };
static uint8_t descent = DS_NONE;
static int descentObj = -1;
static float transitT = 0.f;
static float returnFx = 0.f;             // the beam's afterglow when you come back up
static uint8_t returnKind = 0;
static float transitShipX = 40.f;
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
static void drawSubSprite(int cx, int cy, float s) {
  int w = (int)(26 * s), h = (int)(10 * s);
  cv.fillEllipse(cx, cy, w / 2, h / 2, rgb(240, 200, 70));
  cv.fillRect(cx - (int)(3 * s), cy - h / 2 - (int)(5 * s), (int)(7 * s), (int)(6 * s), rgb(220, 180, 60));
  cv.fillCircle(cx + w / 4, cy, (int)(2 * s) + 1, rgb(120, 220, 255));
  cv.drawLine(cx - w / 2 - (int)(3 * s), cy - (int)(3 * s), cx - w / 2 - (int)(3 * s), cy + (int)(3 * s), rgb(160, 130, 50));
}

static void drawShipSide(int cx, int cy, float wpx, bool flip) {
  uint8_t t = sm::sheet().activeShip;
  const ShipArt *a = nullptr;
  int aw = SHIP_ART_W, ah = SHIP_ART_H;
  if (t != sm::SHIP_MANTIS) { a = t == sm::SHIP_FALCOR ? &SHIP_FALCOR : t == sm::SHIP_HONEYBEE ? &SHIP_HONEYBEE : t == sm::SHIP_MALTESE ? &SHIP_MALTESE : &SHIP_GHOST; aw = a->w; ah = a->h; }
  int iw = (int)wpx, ih = iw * ah / aw, x0 = cx - iw / 2, y0 = cy - ih / 2;
  for (int j = 0; j < ih; j++) for (int i = 0; i < iw; i++) {
    int u = (flip ? iw - 1 - i : i) * aw / iw, v = j * ah / ih;
    uint16_t c = a ? (a->px[v * aw + u] ? a->pal[a->px[v * aw + u]] : 0) : SHIP_ART[v * SHIP_ART_W + u];
    if (c) cv.drawPixel(x0 + i, y0 + j, c);
  }
}

static void drawTransit() {
  const Obj &b = objs[descentObj];
  const core::Recipe &r = worldRecipe(b);
  bool ocean = b.bodyType == BT_OCEAN;
  float T = transitT;
  cv.fillSprite(rgb(1, 2, 5));
  // stars that drift with the orbit
  uint32_t h = b.seed;
  for (int i = 0; i < 70; i++) {
    h = h * 1664525u + 1013904223u;
    int x = (int)((h >> 8) % W), y = (int)((h >> 20) % 160);
    x = (int)(x - T * 6.f + W) % W;
    cv.drawPixel(x, y, (h & 7) ? rgb(150, 160, 190) : rgb(255, 245, 220));
  }
  // pull back to low orbit, then follow the beam down
  float follow = clampf((T - 2.9f) / 1.3f, 0.f, 1.f);
  float ease = follow * follow * (3.f - 2.f * follow);
  float pull = clampf(T / 0.8f, 0.f, 1.f);
  float Rp = 560.f * (1.f + (1.f - pull) * 2.f) * (1.f + ease * 3.f);
  float limbY = 160.f - ease * 150.f + (1.f - pull) * -60.f;
  drawWorldLimb(b, r, 160.f, limbY + Rp, Rp, T * 0.05f + (float)(b.seed & 255) * 0.02f);
  // the ship, skimming low over the curve
  float shipX = 60.f + T * 30.f, shipY = limbY - 56.f - ease * 170.f + sinf(T * 2.f) * 2.f;
  transitShipX = shipX;
  float beamOn = clampf((T - 1.0f) / 0.25f, 0.f, 1.f);
  if (beamOn > 0.f && shipY > -40.f) {
    float beamTop = shipY + 14.f, beamBot = (float)H;
    uint16_t outer = ocean ? rgb(120, 30, 100) : rgb(0, 115, 115);
    uint16_t inner = ocean ? rgb(200, 90, 170) : rgb(90, 230, 220);
    float wob = 1.f + 0.25f * sinf(T * 17.f);
    int wO = (int)(9 * beamOn * wob), wI = (int)(4 * beamOn * wob);
    cv.fillRect((int)shipX - wO, (int)beamTop, wO * 2, (int)(beamBot - beamTop), outer);
    cv.fillRect((int)shipX - wI, (int)beamTop, wI * 2, (int)(beamBot - beamTop), inner);
    for (int k = 0; k < 18; k++) {   // sparkles riding the beam down
      float u = fmodf(T * 0.9f + k * 0.0557f, 1.f);
      int sx = (int)shipX + (int)(sinf(k * 2.1f + T * 5.f) * wO * 1.2f), sy = (int)(beamTop + u * (beamBot - beamTop));
      cv.drawPixel(sx, sy, ocean ? rgb(90, 240, 255) : rgb(210, 255, 250));
      if (k & 1) cv.drawPixel(sx + 1, sy, ocean ? rgb(160, 250, 255) : rgb(150, 255, 240));
    }
    if (ocean) {   // the sub drops away down the beam
      float u = clampf((T - 1.2f) / 2.6f, 0.f, 1.f);
      drawSubSprite((int)shipX, (int)(beamTop + 14.f + u * (H - beamTop - 10.f) * (1.f - ease * 0.3f)), 1.4f + ease * 2.f);
    }
  }
  if (shipY > -60.f) drawShipSide((int)shipX, (int)shipY, 104.f, false);
  // and the fade into the world below
  float fade = clampf((T - (TRANSIT_LEN - 0.7f)) / 0.7f, 0.f, 1.f);
  if (fade > 0.f) {
    uint16_t to = ocean ? rgb(150, 60, 140) : rgb(110, 235, 225);
    for (int y = 0; y < H; y += 2) for (int x = (y >> 1) & 1; x < W; x += 2)
      if (((x * 7 + y * 13) & 15) < (int)(fade * 16.f)) cv.fillRect(x, y, 2, 2, fade > 0.85f ? rgb(255, 255, 255) : to);
  }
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
    else { const ShipArt *a = st == sm::SHIP_FALCOR ? &SHIP_FALCOR : st == sm::SHIP_HONEYBEE ? &SHIP_HONEYBEE : st == sm::SHIP_MALTESE ? &SHIP_MALTESE : &SHIP_GHOST;
           tk.ship = core::Sprite{a->w, a->h, a->pal, a->px, nullptr}; }
  }
  tk.worldKey = b.seed;
  { char jb[72]; snprintf(jb, sizeof(jb), b.bodyType == BT_OCEAN ? "Took the sub down into %s." : "Beamed down to %s.", b.name); sm::journalAdd(jb); }
  saveAll();
  if (!core::worldDirector()) { returnFromWorld(); return; }   // SpaceMantis on its own: there is no world down there
  core::worldGo(tk.to);
}

// ---------------- coming back up ----------------
static void returnFromWorld() {
  const core::Ticket &tk = core::g_ticket;
  descent = DS_NONE; transitT = 0.f;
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
    shipB = Basis::facing(norm(along - out * 1.5f), out);    // nose down: the world's curve fills the bottom of the glass
    target = bi;
  }
  shipSpeed = 0.f; rateYaw = ratePitch = rateRoll = 0.f;
  for (auto &o : objs) if (o.kind != K_NONE) o.prevSide = dot(shipPos - o.p, o.o.f);
  descentObj = -1;
  returnFx = 1.f; returnKind = tk.to == core::W_SEA ? 1 : 0;
  // the haul: specimens into the hold (the data is already safe in the logbook)
  const core::Haul &h = tk.haul;
  int stowed = 0, released = 0;
  if (h.fish) { if (sm::haulAdd("alien fish", h.fish, true)) stowed += h.fish; else released += h.fish; }
  if (h.bugs) { if (sm::haulAdd("alien insects", h.bugs, true)) stowed += h.bugs; else released += h.bugs; }
  char b[112];
  if (stowed || h.species) snprintf(b, sizeof(b), "BACK ABOARD | %d SPECIES LOGGED | %d SPECIMENS STOWED", (int)h.species, stowed);
  else snprintf(b, sizeof(b), "BACK ABOARD. %s FALLS AWAY BELOW.", tk.worldName);
  setBanner(b, 3200);
  if (released) noteBanner("HOLD FULL - SOME SPECIMENS WERE RELEASED", 2600);
  else if (core::logbook().data) { snprintf(b, sizeof(b), "EXPLORATION DATA: %dcr - SELL AT ANY BOARD", (int)core::logbook().data); noteBanner(b, 3000); }
  { char jb[72]; snprintf(jb, sizeof(jb), "Back from %s. %d species logged, %d specimens.", tk.worldName, (int)h.species, stowed); sm::journalAdd(jb); }
  hx::swell(0.45f, 0.08f, 0.6f);
  spaceSfx(sm::SSFX_BEAMUP);
  saveAll();
}

static void drawReturnFx() {
  if (returnFx <= 0.f) return;
  float k = returnFx;
  uint16_t c = returnKind ? rgb(200, 80, 170) : rgb(90, 230, 220);
  if (k > 0.75f) {   // the last of the beam, fading off the glass
    float u = (k - 0.75f) / 0.25f;
    for (int y = 0; y < H; y += 2) for (int x = (y >> 1) & 1; x < W; x += 2)
      if (((x * 7 + y * 13) & 15) < (int)(u * 14.f)) cv.fillRect(x, y, 2, 2, c);
  }
  for (int i = 0; i < 4; i++) cv.drawCircle(160, 120, (int)((1.f - k) * 220.f) + i * 7, shade(c, k));
  if (returnKind) for (int s = 0; s < 14; s++) cv.drawPixel((int)(160 + sinf(s * 2.4f + tNow) * (1.f - k) * 150.f), (int)(120 + cosf(s * 1.7f) * (1.f - k) * 110.f), rgb(90, 240, 255));
}
