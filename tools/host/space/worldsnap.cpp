// The worlds you can go down to: approach, PROBE, EXCURSION, the descent, the beam-down scene, the return.
// Draw logs -> PNGs (render.py), like snap.cpp.
#include "harness_core.inc"
void M5Class::update() { g_ms += 8; BtnA.p=BtnB.p=BtnC.p=false; Touch.d = TouchDetail{}; Imu.data.accel={0,0,1}; }
static void step(int n) { for (int i=0;i<n;i++){ uint32_t now=millis(); static uint32_t prev=now; dt=clampf((now-prev)/1000.f,0.008f,0.05f); prev=now; tNow+=dt; updateInput(); updateWorld(); hx::update(dt);} }
static void snap(const char *name) { char p[64]; snprintf(p,sizeof p,"snaps/%s.log",name); g_log=fopen(p,"w"); draw(); fclose(g_log); g_log=nullptr; }
static void faceTo(V3 p, float yawOff=0, float pitchOff=0){ shipB = Basis::facing(norm(p-shipPos), V3{0,1,0}); shipB.yaw(yawOff); shipB.pitch(pitchOff); shipB.fix(); }
static int worldOf(uint8_t bt) {
  for (int i=0;i<MAX_OBJ;i++) if (objs[i].kind==K_BODY && objs[i].bodyType==bt) return i;
  V3 dir = norm(shipB.f + shipB.r*(bt == BT_OCEAN ? -1.2f : 0.4f));
  spawnBody(bt, 700.f, 170.f, dir);
  for (int i=0;i<MAX_OBJ;i++) if (objs[i].kind==K_BODY && objs[i].bodyType==bt) return i;
  return -1;
}
static void at(int w, float surfK, float yawOff=0.f) { Obj &b = objs[w]; V3 out = norm(shipPos - b.p); if (len(shipPos-b.p) < 1) out = V3{0,0,-1}; shipPos = b.p + out * (b.radius * (1.f + surfK)); prevShipPos = shipPos; faceTo(b.p, yawOff, 0.02f); }
int main() {
  setup(); bannerUntil = 0; crossFlash = 0; bootOpen = false;
  for (auto &o : objs) if (o.kind == K_BODY && !isStarBody(o.bodyType)) o.kind = K_NONE;   // a clean sky: our two worlds
  sunDir = norm(V3{0.5f, 0.4f, -0.75f});
  int tw = worldOf(BT_ROCKY), ow = worldOf(BT_OCEAN);
  const core::Recipe &tr = worldRecipe(objs[tw]);
  printf("terra: %s  %s  (seed %08x)\n", objs[tw].name, tr.typeName, (unsigned)objs[tw].seed);
  const core::Recipe &orr = worldRecipe(objs[ow]);
  printf("ocean: %s  %s\n", objs[ow].name, orr.typeName);
  // approach: the world fills a third of the sky; PROBE
  target = -1; at(tw, 1.4f, 0.2f); step(2); printf("auto-lock on approach: %s\n", target == tw ? "yes" : "NO");
  at(tw, 2.2f, 0.2f); target = tw; printf("before w01: tw kind=%d bt=%d seed=%08x -> %s; ow -> %s\n", objs[tw].kind, objs[tw].bodyType, (unsigned)objs[tw].seed, worldRecipe(objs[tw]).typeName, worldRecipe(objs[ow]).typeName); snap("w01_approach_probe");
  runVerb(VB_PROBE); printf("theater=%d obj=%d boot=%d lost=%d status=%d map=%d station=%d\n", theater, theaterObj, bootOpen, lostOpen, statusOpen, mapOpen, stationOpen); step(200); snap("w02_probed");
  printf("logbook: %d data, %d worlds\n", (int)core::logbook().data, core::logbook().worldsProbed);
  // fly on in: EXCURSION
  bannerUntil = 0; at(tw, 0.45f, 0.35f); target = tw; snap("w03_excursion_verb");
  // the autopilot takes it down
  runVerb(VB_EXCURSION); step(60); snap("w04_autopilot");
  int guard = 0; while (descent == DS_AUTO && guard++ < 4000) step(1);
  printf("autopilot: %d frames to the surface, descent=%d\n", guard, descent);
  // the beam-down scene
  const float T[4] = {0.4f, 1.6f, 3.0f, 3.9f}; const char *N[4] = {"w05_transit_pullback", "w06_transit_beam", "w07_transit_follow", "w08_transit_fade"};
  for (int k = 0; k < 4; k++) { transitT = T[k]; snap(N[k]); }
  transitT = 0.f; while (descent == DS_TRANSIT && core::worldPending() == core::W_NONE) step(1);
  printf("ticket: to=%d %s %s\n", core::worldPending(), core::g_ticket.worldName, core::g_ticket.recipe.typeName);
  // back up from the planet with a haul
  core::worldClearPending(); core::g_ticket.haul.fish = 2; core::g_ticket.haul.bugs = 3; core::g_ticket.haul.species = 4;
  sm::spaceReturn(); step(4); snap("w09_returned");
  step(120); snap("w10_after_return");
  // the ocean world: a manual descent, flown in by hand, and the sub away
  bannerUntil = 0; at(ow, 1.4f, 0.25f); target = ow; snap("w11_ocean_world");
  at(ow, 0.12f, 0.0f); snap("w12_ocean_low");
  checkDescent(); at(ow, 0.05f, 0.0f); step(1);
  for (int k = 0; k < 3; k++) { transitT = T[k + 1]; char nm[32]; snprintf(nm, sizeof nm, "w%02d_sub_drop_%d", 13 + k, k); snap(nm); }
  // the pilot's records: the worlds log, the license, and selling it all at a station board
  descent = DS_NONE; transitT = 0.f; bannerUntil = 0;
  core::logCredit(1, 0x5C42u, "XANVI CLIMBER", "MANTIS-3457", "MANTIS-3458");   // two species logged with another pilot (signals)
  core::logCredit(1, 0x5C61u, "ORTH FLUTTERWING", "MANTIS-3458", "");
  statusOpen = true; statusPage = 2; snap("w16_worlds_log");
  statusPage = 0; snap("w17_license"); statusOpen = false;
  int st = -1; for (int i = 0; i < MAX_OBJ; i++) if (objs[i].kind == K_STATION) st = i;
  if (st >= 0) { dockNow(st); step(330); snap("w18_board_sell"); stationChoice = 3; printf("board: data %d, hold %d -> ", (int)core::logbook().data, (int)sm::sheet().holdUsed);
                 int32_t cr = sm::sheet().credits; stationCommit(); printf("credits %+d, data now %d\n", (int)(sm::sheet().credits - cr), (int)core::logbook().data); }
  return 0;
}
