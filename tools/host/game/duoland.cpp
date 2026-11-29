// Two pilots, one shared sky, and a world in it (signals): run two copies at once, SM_DEVICE=1 and SM_DEVICE=2
// (duoland.sh does). The whole game on each, the director and all three worlds, talking over localhost UDP.
//   1. pair and meet in the shared sky: both see the same world (same name, same seed)
//   2. device 1 (the anchor) beams down and stays down well past the 8 s signal timeout; device 2 keeps hearing
//      it, sees it parked over the world with its beam down, and flies the anchor's ships meanwhile
//   3. the anchor comes back up: still paired, its ships are where the guest left them
//   4. both go down at once, both come back: still one sky
//   5. the surface duo: both down together. The anchor leads (a tie); the guest lands beside it and mirrors its
//      dream (the same things around them, the same distance walked, the same clock); a wave; a creature scanned
//      by both is CONFIRMED (a bonus, credits); a fish offered and taken; the guest walks 25 m off (the dreams
//      part) and back (they cohere); the anchor calls its ship and the guest sees it go
//      (or, when the shared world is an ocean, the same in the depths: the guest drops in beside the anchor's sub
//      and its sea becomes the anchor's; no fish to trade down there. SM_MEET_WORLD=ocean / terra picks which)
#include "host_game.inc"
#include <unistd.h>

static int fails = 0, dev = 1;
static void check(bool ok, const char *w) { printf("[dev%d] %s %s\n", dev, ok ? "ok  " : "FAIL", w); fflush(stdout); if (!ok) fails++; }
static bool has(const char *k) { return strstr(sm::hostState(), k) != nullptr; }
static void (*s_perFrame)() = nullptr;   // (films: something a pilot does at a moment, while the test waits)
static void frame() { g_us += 33000; loop(); if (s_perFrame) s_perFrame(); M5.BtnA.clear(); M5.BtnB.clear(); M5.BtnC.clear(); usleep(2500); }
template <typename F> static bool waitFor(F cond, int frames) { for (int i = 0; i < frames; i++) { frame(); if (cond()) return true; } return false; }
static void frames(int n) { for (int i = 0; i < n; i++) frame(); }
static bool down() { return core::worldBytes() != 0; }
namespace mp { const char *hostDuoState(); void hostDuoNudge(float dx, float dy); void hostDuoNear(int &n, uint32_t &x); void hostDuoScan(uint32_t key);
               void hostDuoGiveFish(); bool hostDuoTake(); void hostDuoWave(); void hostDuoFace(); const char *hostDuoCredit(uint32_t key); }
namespace sea { const char *hostDuoState(); void hostDuoNudge(float dx, float dy); void hostDuoNear(int &n, uint32_t &x); void hostDuoScan(uint32_t key);
                void hostDuoWave(); void hostDuoFace(); const char *hostDuoCredit(uint32_t key); }
struct DuoApi { const char *(*state)(); void (*nudge)(float, float); void (*near)(int &, uint32_t &); void (*scan)(uint32_t); void (*wave)(); void (*face)(); const char *(*credit)(uint32_t); };
static const DuoApi PLANET_DUO = {mp::hostDuoState, mp::hostDuoNudge, mp::hostDuoNear, mp::hostDuoScan, mp::hostDuoWave, mp::hostDuoFace, mp::hostDuoCredit};
static const DuoApi SEA_DUO = {sea::hostDuoState, sea::hostDuoNudge, sea::hostDuoNear, sea::hostDuoScan, sea::hostDuoWave, sea::hostDuoFace, sea::hostDuoCredit};
static const DuoApi *D = &PLANET_DUO;
static bool duo(const char *k) { return strstr(D->state(), k) != nullptr; }
static float duoDist() { const char *p = strstr(D->state(), "dist="); return p ? (float)atof(p + 5) : -1.f; }
static void screen(const char *path) {   // what this device's screen shows (the frame and the overlay)
  FILE *f = fopen(path, "wb"); if (!f) return; fprintf(f, "P6\n320 240\n255\n");
  static uint16_t row[320];
  for (int y = 0; y < 240; y++) { core::compositeRow(y, row); for (int x = 0; x < 320; x++) { uint16_t v = row[x]; uint8_t c[3] = {(uint8_t)((v >> 8) & 0xF8), (uint8_t)((v >> 3) & 0xFC), (uint8_t)((v << 3) & 0xF8)}; fwrite(c, 1, 3, f); } }
  fclose(f);
}
// A pilot's hands on the sub's real controls: lean the Core2 (the IMU) toward where the compass shows the other sub,
// tip it to climb or dive toward them. The helm turns at its own rates, with its own heavy feel.
static float stateNum(const char *k) { const char *p = strstr(D->state(), k); return p ? (float)atof(p + strlen(k)) : 0.f; }
static void tiltDeg(float leanDeg, float tipDeg) {
  float R = leanDeg * 0.0174533f, P = (90.f + tipDeg) * 0.0174533f;
  M5.Imu.data.accel = {sinf(R), cosf(R) * cosf(P), cosf(R) * sinf(P)};
}
static void handsOff() { tiltDeg(0.f, 0.f); }
// ...and the throttle, as a pilot works it: a finger on the slider (up: faster) to catch up, C (cruise) once close.
namespace sea { void helmSetThrottle(float t); void hostLights(bool on); void hostNight(); void hostPoses(float *me, float *them); void hostFly(float yaw, float pitch, float thr, float dt); }
// DUO_FILM (ocean): a film at midnight, on the shared clock, phases of 6 s. Hover: the follower (the camera) hovers
// and turns to watch while the leader pilots around it, near and far. Follow: the leader meanders on, the follower
// follows. Each under four lights: both floods on / mine off / theirs off / both off. The follower writes every
// frame (film/f%05d.ppm), the sound (film/audio.raw) and which phase each frame is in (film/phases.txt).
static const float FT0 = 10.f, FPH = 6.f; static const int FN = 8;
namespace mp { void hostPoses(float *me, float *them); void hostWalk(float yaw, float speed, float dt); void hostWalkRelease(); void hostTimeOfDay(float tod); void hostFlashlight(bool on); }
// DUO_FILM (land): the same idea on foot. Phases of 7 s: watching (standing, turning to watch) by day, then at night
// with my flashlight on; following by day, then at night.
static void filmLand(bool lead) {
  if (!lead) mkdir("../film", 0755);
  FILE *ph = lead ? nullptr : fopen("../film/phases.txt", "w"), *au = lead ? nullptr : fopen("../film/audio.raw", "wb");
  int n = 0; double debt = 0.0; static int16_t blk[256]; int lastP = -2;
  for (;;) {
    float t = stateNum(" t="), u = t - FT0;
    int p = u < 0.f ? -1 : (int)(u / 7.f);
    if (p >= 4) break;
    bool night = p == 1 || p == 3, follow = p >= 2;
    if (p != lastP) { mp::hostTimeOfDay(night ? 0.02f : 0.42f); mp::hostFlashlight(night); lastP = p; }   // (both flashlights, at night)
    float me[4], th[4]; mp::hostPoses(me, th);
    float dx = th[0] - me[0], dy = th[1] - me[1], dist = sqrtf(dx * dx + dy * dy), face = atan2f(dy, dx);
    if (p < 0) mp::hostWalk(me[3], 0.f, 0.033f);
    else if (lead) {
      if (!follow) {   // round the camera, in and out: 4 m to 12 m
        float a = t * 0.22f + 1.6f, r = 8.f - 4.f * cosf(t * 0.35f);
        float px = th[0] + cosf(a) * r - me[0], py = th[1] + sinf(a) * r - me[1], pd = sqrtf(px * px + py * py);
        mp::hostWalk(atan2f(py, px), fminf(0.22f, 0.05f + pd * 0.03f), 0.033f);
      } else mp::hostWalk(1.f + 1.0f * sinf(t * 0.4f), 0.14f, 0.033f);
    } else {
      if (!follow) mp::hostWalk(face, 0.f, 0.033f);
      else mp::hostWalk(face, fmaxf(0.f, fminf(0.3f, 0.14f + (dist - 5.f) * 0.04f)), 0.033f);
    }
    frame();
    if (lead && p >= 0) screen("/dev/null");
    if (!lead && p >= 0) {
      char f[48]; snprintf(f, sizeof f, "../film/f%05d.ppm", n++); screen(f);
      fprintf(ph, "%d %.1f\n", p, dist);
      for (debt += core::AUDIO_SR * 0.033; debt >= 256.0; debt -= 256.0) { core::audioRender(blk, 256); fwrite(blk, 2, 256, au); }
    }
  }
  if (ph) fclose(ph); if (au) fclose(au);
  mp::hostWalkRelease(); mp::hostTimeOfDay(0.42f); mp::hostFlashlight(false);
}
static void filmDuo(bool lead) {
  if (!lead) mkdir("../film", 0755);
  FILE *ph = lead ? nullptr : fopen("../film/phases.txt", "w"), *au = lead ? nullptr : fopen("../film/audio.raw", "wb");
  sea::hostNight();
  int n = 0; double debt = 0.0; static int16_t blk[256];
  for (;;) {
    // phases: their floods on longer than off (that's what's being judged)
    static const float LEN[FN] = {9.f, 7.f, 4.f, 4.f, 9.f, 7.f, 4.f, 4.f};
    float t = stateNum(" t="), u = t - FT0;
    int p = u < 0.f ? -1 : 0;
    for (float acc = 0.f; p >= 0 && p < FN && u >= acc + LEN[p]; acc += LEN[p], p++) {}
    if (p >= FN) break;
    int combo = p < 0 ? 0 : p % 4; bool follow = p >= 4;
    float me[4], th[4]; sea::hostPoses(me, th);
    float dx = th[0] - me[0], dy = th[1] - me[1], dz = th[2] - me[2], dist = sqrtf(dx * dx + dy * dy);
    float face = atan2f(dy, dx), look = atan2f(dz, fmaxf(1.f, dist));
    if (p < 0) { sea::hostFly(me[3], 0.f, 0.f, 0.033f); }             // (until the film starts: both hold still)
    else if (lead) {
      sea::hostLights(combo <= 1);
      if (!follow) {   // round the camera, in and out: 5 m to 16 m
        float a = t * 0.22f + 1.6f, r = 10.5f - 5.5f * cosf(t * 0.35f);
        float px = th[0] + cosf(a) * r - me[0], py = th[1] + sinf(a) * r - me[1], pd = sqrtf(px * px + py * py);
        sea::hostFly(atan2f(py, px), atan2f(th[2] - me[2], fmaxf(1.f, pd)) * 0.5f + 0.38f * sinf(t * 1.1f), fminf(0.8f, 0.2f + pd * 0.06f), 0.033f);   // (nosing up and down as it goes)
      } else sea::hostFly(1.f + 1.0f * sinf(t * 0.4f), 0.3f * sinf(t * 0.9f), 0.42f, 0.033f);   // a meander, swinging wide: the camera behind sees its beams sideways
    } else {
      sea::hostLights(combo == 0 || combo == 2);
      if (!follow) sea::hostFly(face, look * 0.7f, 0.f, 0.033f);                    // hover, turning to watch
      else sea::hostFly(face, look * 0.7f, fmaxf(0.f, fminf(1.f, 0.42f + (dist - 10.f) * 0.08f)), 0.033f);   // keep 10 m back
    }
    frame();
    if (lead && p >= 0) screen("/dev/null");   // (the same work per frame on both, so the two clocks keep pace)
    if (!lead && p >= 0) {
      char f[48]; snprintf(f, sizeof f, "../film/f%05d.ppm", n); screen(f);
      n++;
      fprintf(ph, "%d %.1f\n", p, dist);
      for (debt += core::AUDIO_SR * 0.033; debt >= 256.0; debt -= 256.0) { core::audioRender(blk, 256); fwrite(blk, 2, 256, au); }
    }
  }
  if (ph) fclose(ph); if (au) fclose(au);
  sea::hostLights(true); sea::helmSetThrottle(0.5f);
}
static int s_touchFrames = 0, s_chase = 0;
static bool s_aimLight = false;   // look where their beam lands, not at their hull   // (s_touchFrames: unused)
static void throttleTo(float t) { sea::helmSetThrottle(t); }   // (the sub speeds up and slows as it really does)
static void fingers() {}
static void steerToward() {
  fingers();
  if (!duo("here=1")) { handsOff(); return; }
  float rel = stateNum(s_aimLight ? "lrel=" : "rel="), up = stateNum(s_aimLight ? "lup=" : "up="), dist = stateNum("dist=");
  if (s_touchFrames == 0 && s_chase < 3) {   // (3: hands off the throttle)
    if (dist > 11.f && s_chase != 1 && fabsf(rel) < 45.f) { throttleTo(0.9f); s_chase = 1; }      // they're pulling away: open her up
    else if (dist < 9.f && s_chase != 2) { throttleTo(0.5f); s_chase = 2; }   // close enough: back to cruise
  }
  float lean = fabsf(rel) < 2.f ? 0.f : -fmaxf(-24.f, fminf(24.f, rel * 0.9f));   // (the IMU's x reads the other way)
  float tip = fabsf(up) < 3.f ? 0.f : -fmaxf(-14.f, fminf(14.f, up * 0.5f));
  tiltDeg(lean, tip);
}
static void holdB() { M5.BtnB.hold = true; frame(); }   // the view: classic / cockpit
static void film(const char *tag, int n, bool steer) {  // DUO_FILM: frames of this device's screen, for a gif
  if (!getenv("DUO_FILM")) { for (int i = 0; i < n; i++) { if (steer) steerToward(); frame(); } handsOff(); return; }
  for (int i = 0; i < n; i++) {
    if (steer) steerToward();
    frame();
    if (getenv("DUO_TRACE") && i % 10 == 0) printf("[dev%d] %s %d rel=%.1f up=%.1f dist=%.1f spd=%.2f tspd=%.2f\n", dev, tag, i, stateNum("rel="), stateNum("up="), stateNum("dist="), stateNum("spd="), stateNum("tspd="));
    if (i % 2 == 0) { char p[64]; snprintf(p, sizeof p, "../film_%s_%d_%03d.ppm", tag, dev, i / 2); screen(p); }
  }
  handsOff();
}
static void goDown() { sm::hostTripShared(); }
static void comeUp(bool ocean) { if (ocean) sea::hostRecall(); else mp::hostCallShip(); }

int main() {
  const char *e = getenv("SM_DEVICE"); dev = e ? atoi(e) : 1;
  setup();
  frames(30);
  sm::hostCommission();
  check(waitFor([] { return has("phase=2"); }, 3000), "paired");
  sm::hostJoinMeeting();
  check(has("meet=1"), "in the shared sky");
  check(waitFor([] { return has("peer=1"); }, 2000), "the other pilot's ship is here");
  char wn[24]; int ws = sm::hostSharedWorld(wn, sizeof wn);
  check(ws != 0, "the shared sky has a world to land on");
  bool ocean = sm::hostSharedOcean();
  printf("[dev%d] WORLD %s %08x %s\n", dev, wn, (unsigned)ws, ocean ? "ocean" : "terra"); fflush(stdout);
  D = ocean ? &SEA_DUO : &PLANET_DUO;
  frames(60);
  // ---- 2. the anchor goes down
  if (dev == 1) {
    sm::hostSpawnTraveler();
    frames(30);                              // (shared)
    float leftX = sm::hostShipX(0); int leftN = sm::hostShipsIFly();
    goDown();
    check(waitFor(down, 400), "anchor: beamed down to the shared world");
    frames(420);                             // 14 s on the surface: past the 8 s timeout
    check(has("phase=4"), "anchor: still paired after 14 s down on the world");
    comeUp(ocean);
    check(waitFor([] { return !down(); }, 400), "anchor: back in space");
    frames(120);
    check(has("peer=1") && has("phase=4"), "anchor: the other pilot is still here");
    float backX = sm::hostShipX(0);
    printf("[dev1]    traveler x: %.1f when I left, %.1f when I'm back\n", leftX, backX);
    bool retired = sm::hostShipsIFly() < leftN;   // (or it flew off far enough for the guest's sky to retire it: gone here too)
    check(retired || fabsf(backX - leftX) > 20.f, "anchor: the shared ship kept flying while I was down (the guest flew it)");
  } else {
    check(waitFor([] { return has("peerAway=1"); }, 700), "guest: sees the anchor beam down");
    check(sm::hostRemoteBeam(), "guest: its ship waits over the world with the beam down");
    if (getenv("DUO_SNAP")) { frames(20); sm::hostFaceRemote(); g_log = fopen("../peerbeam.log", "w"); frame(); fclose(g_log); g_log = nullptr; }
    check(sm::hostShipsIFly() > 0, "guest: the anchor's ships are here");
    float x0 = sm::hostShipX(0);
    frames(300);
    check(has("phase=4") && has("peer=1"), "guest: never lost the signal while the anchor was down (10 s)");
    check(has("peerAway=1"), "guest: still away");
    check(fabsf(sm::hostShipX(0) - x0) > 20.f, "guest: flying the anchor's ships meanwhile");
    check(waitFor([] { return has("peerAway=0"); }, 900), "guest: the anchor is back in the sky");
    frames(60);
  }
  // ---- 4. both at once
  frames(60);
  goDown();
  check(waitFor(down, 400), "both: down on the world");
  frames(300);
  comeUp(ocean);
  check(waitFor([] { return !down(); }, 400), "both: back in space");
  check(waitFor([] { return has("peerAway=0") && has("peer=1"); }, 600), "both: one sky again, the other pilot here");
  check(has("phase=4"), "both: still paired");
  // ---- 5. the surface duo
  frames(90);
  goDown();
  check(waitFor(down, 400), "duo: down on the world together");
  check(waitFor([] { return duo("here=1") && !duo("leader=-1"); }, 300), "duo: each sees the other; a leader is settled");
  static bool lead; lead = duo("leader=1");
  printf("[dev%d]    I %s\n", dev, lead ? "lead (I was down first, or hold the anchor)" : "follow: their dream is mine");
  if (!lead) {
    check(waitFor([] { return duo("live=1"); }, 300), "duo: the follower's field is the leader's (the mirror filled)");
    float d = duoDist();
    printf("[dev%d]    landed %.1f m from the leader\n", dev, d);
    check(d > 1.f && d < (ocean ? 10.f : 4.f), "duo: landed beside the leader");
  }
  if (ocean && getenv("DUO_FILM")) filmDuo(lead);
  if (!ocean && getenv("DUO_FILM")) filmLand(lead);
  frames(120);
  { int n; uint32_t x; D->near(n, x); printf("[dev%d] NEAR %d %08x\n", dev, n, (unsigned)x); fflush(stdout); }
  printf("[dev%d]    %s\n", dev, D->state());
  if (getenv("DUO_SNAP")) {
    if (ocean) film("snap", 60, true); else { D->face(); frames(8); }
    char p[40]; snprintf(p, sizeof p, "../duo_%s_%d.ppm", ocean ? "sea" : "surface", dev); screen(p);
  }
  // the follower takes the stick: turns toward the other sub, opens the throttle to catch up, settles in behind it;
  // then Hold B for the cockpit and keeps flying (the leader just cruises on, hands off)
  // a wave
  if (dev == 1) { D->wave(); frames(60); }
  else check(waitFor([] { return duo("waves=1"); }, 300), "duo: the anchor's wave arrives");
  // a creature, scanned by both: confirmed
  const uint32_t K = ocean ? 0x5EA000u + 5u : 0x5C40u + 2 * 16u;
  if (dev == 1) { D->scan(K); frames(90); }
  else { check(waitFor([] { return duo("theirScans=1"); }, 300), "duo: the anchor's scan arrives"); D->scan(K); }
  check(waitFor([] { return duo("confirmed=1"); }, 300), "duo: the species is CONFIRMED (both scanned it)");
  printf("[dev%d]    credit: %s\n", dev, D->credit(K));
  check(strstr(D->credit(K), "found=MANTIS-3457") && strstr(D->credit(K), "confirmed=MANTIS-3458"), "duo: credits: found by the first, confirmed by the second");
  frames(60);
  // a fish, offered and taken (on land: the sea keeps no specimens)
  if (ocean) {
  } else if (dev == 1) {
    mp::hostDuoGiveFish();
    check(waitFor([] { return duo("fish=0"); }, 600), "duo: the guest took the fish (it left my hold)");
  } else {
    check(waitFor([] { return mp::hostDuoTake(); }, 400), "duo: the anchor offers a fish");
    check(duo("fish=1"), "duo: the fish is in my hold");
    frames(60);
  }
  frames(60);
  // apart and back together
  if (!lead) {
    D->nudge(0.f, 25.f);                    // (25 m away from them)
    check(waitFor([] { return duo("together=0"); }, 60), "duo: 25 m off, the dreams part");
    frames(30);
    D->nudge(0.f, -(duoDist() - 3.f));      // (and back beside them: the leader swam on meanwhile)
    check(waitFor([] { steerToward(); return duo("live=1"); }, 300), "duo: back beside them, the dreams cohere again");   // (steering after them)
    handsOff();
    if (!duo("live=1")) printf("[dev%d]    then: %s\n", dev, D->state());
  } else frames(420);
  frames(60);
  // the anchor goes up; the guest sees it go
  if (dev == 1) { comeUp(ocean); check(waitFor([] { return !down(); }, 400), "duo: the anchor beams up"); frames(200); }
  else {
    check(waitFor([] { return duo("here=0"); }, 1600), "duo: the follower sees the leader go");
    comeUp(ocean); check(waitFor([] { return !down(); }, 400), "duo: the guest beams up too");
  }
  check(waitFor([] { return has("peer=1") && has("peerAway=0"); }, 4000), "duo: one sky again");   // (space frames run faster here than the planet's)
  frames(240);   // (stay in the sky a while: the other copy may still be checking)
  printf("[dev%d] %s\n", dev, fails ? "FAILED" : "ALL OK");
  return fails ? 1 : 0;
}
