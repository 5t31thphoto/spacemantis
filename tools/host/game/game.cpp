// The whole game on the desktop: the director (src/main.cpp) with all three worlds linked into one program.
// A round trip: space -> EXCURSION -> the beam-down -> a planet (scan, call the ship) -> back to space ->
// an ocean world -> the sub's dive -> RECALL -> space. Checks the handoffs, the haul and the logbook, that the
// worlds' buffers go back each time, and that a second visit to the same world is the same world.
// Frames: space as draw logs (render with tools/host/space/render.py), the planet and the sea as PPMs.
#include <map>
#include <string>
#include <vector>
#include <cstdlib>
#include <cmath>
#include <sys/stat.h>
#include "M5Unified.h"
#include "Preferences.h"
#include "SD.h"
#include "../../../src/core/world.h"
#include "../../../src/core/logbook.h"
#include "../../../src/core/display.h"
#include "../../../src/core/frame.h"
#include "../../../src/core/mem.h"
#include "../../../src/core/audio.h"
#include "../../../src/space/sound.h"
#include "../../../src/space/sheet.h"

SPIClass SPI;
SDClass SD;
bool SDClass::begin(int, SPIClass &, int) { if (!present) return false; ::mkdir(root.c_str(), 0755); return true; }
bool SDClass::exists(const char *p) { struct stat st; return stat((root + p).c_str(), &st) == 0; }
bool SDClass::mkdir(const char *p) { return ::mkdir((root + p).c_str(), 0755) == 0; }
File SDClass::open(const char *p, const char *mode) { return File(fopen((root + p).c_str(), mode)); }
bool SDClass::remove(const char *p) { return ::remove((root + p).c_str()) == 0; }
bool SDClass::rename(const char *a, const char *b) { return ::rename((root + a).c_str(), (root + b).c_str()) == 0; }
static uint64_t g_us = 1000000;
uint32_t millis() { return (uint32_t)(g_us / 1000); }
uint32_t micros() { return (uint32_t)g_us; }
uint32_t esp_random() { static uint32_t x = 0x9E3779B9u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
void delay(uint32_t ms) { g_us += (uint64_t)ms * 1000; }
EspClass ESP;
M5Canvas* g_hostLastCanvas = nullptr;
M5Class M5;
void M5Class::update() { Touch.prev = touchLatch; touchLatch = Touch.down; }
static std::map<std::string, std::vector<uint8_t>> g_nvs;
bool Preferences::begin(const char *ns, bool) { ns_ = ns; return true; }
size_t Preferences::putBytes(const char *k, const void *v, size_t n) { auto &b = g_nvs[std::string(ns_) + "/" + k]; b.assign((const uint8_t *)v, (const uint8_t *)v + n); return n; }
size_t Preferences::getBytesLength(const char *k) { auto it = g_nvs.find(std::string(ns_) + "/" + k); return it == g_nvs.end() ? 0 : it->second.size(); }
size_t Preferences::getBytes(const char *k, void *v, size_t n) { auto it = g_nvs.find(std::string(ns_) + "/" + k); if (it == g_nvs.end()) return 0; size_t m = n < it->second.size() ? n : it->second.size(); memcpy(v, it->second.data(), m); return m; }
static FILE *g_log = nullptr;
void hostLog(const char *fmt, ...) { if (!g_log) return; va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap); }

void setup();
void loop();
namespace sm { void hostTrip(bool ocean); const char *hostState(); }
namespace mp { void hostCallShip(); bool hostScanAny(); const char* hostScanState(); }
namespace sea { void hostRecall(); }

static int fails = 0;
static void check(bool c, const char *what) { printf("  %s %s\n", c ? "ok  " : "FAIL", what); if (!c) fails++; }
static void frames(int n) { for (int i = 0; i < n; i++) { g_us += 33000; loop(); M5.BtnA.clear(); M5.BtnB.clear(); M5.BtnC.clear(); } }
static void spaceSnap(const char *name) { char p[80]; snprintf(p, sizeof p, "snaps/%s.log", name); g_log = fopen(p, "w"); frames(1); fclose(g_log); g_log = nullptr; }
static void worldSnap(const char *name) {
  char p[80]; snprintf(p, sizeof p, "snaps/%s.ppm", name);
  FILE *f = fopen(p, "wb"); fprintf(f, "P6\n320 240\n255\n");
  static uint16_t row[320];
  for (int y = 0; y < 240; y++) { core::compositeRow(y, row); for (int x = 0; x < 320; x++) { uint16_t v = row[x]; uint8_t c[3] = {(uint8_t)((v >> 8) & 0xF8), (uint8_t)((v >> 3) & 0xFC), (uint8_t)((v << 3) & 0xF8)}; fwrite(c, 1, 3, f); } }
  fclose(f);
}
static int waitFor(uint8_t world, int maxFrames) {   // frames until the director is in that world
  for (int i = 0; i < maxFrames; i++) { frames(1); if (core::g_ticket.to == world && core::worldPending() == core::W_NONE && i > 2) return i; }
  return -1;
}
static uint8_t g_world = core::W_SPACE;
static int runUntilSwitch(int maxFrames) {   // frames until a world asks to leave (and the director switches)
  for (int i = 0; i < maxFrames; i++) { g_us += 33000; loop(); M5.BtnA.clear(); if (core::worldPending() == core::W_NONE && core::worldBytes() != 0) {} }
  return 0;
}

int main() {
  ::mkdir("snaps", 0755);
  setup();
  printf("== boot\n  %s\n", sm::hostState());
  frames(30);
  spaceSnap("g01_space");
  // ---- down to a terrestrial world
  printf("== excursion to a terrestrial world\n");
  sm::hostTrip(false);
  int n = 0;
  while (core::worldBytes() == 0 && n < 1500) { frames(1); n++; }
  check(core::worldBytes() > 0, "the director entered the planet (its buffers are allocated)");
  printf("  %d frames from EXCURSION to the surface; %u bytes of planet buffers; recipe: %s\n", n, (unsigned)core::worldBytes(), core::g_ticket.recipe.typeName);
  uint32_t key = core::g_ticket.worldKey;
  check(strcmp(core::audioProgram()->name, "planet") == 0, "the sound switched to the planet's");
  frames(40); worldSnap("g02_planet_arrival");
  frames(150); worldSnap("g03_planet");
  bool scanned = false;
  for (int k = 0; k < 400 && !scanned; k++) { if (mp::hostScanAny()) scanned = true; frames(1); }
  for (int k = 0; k < 40; k += 5) { printf("    %s\n", mp::hostScanState()); frames(5); }
  frames(60); worldSnap("g04_planet_scan");
  printf("  scanned a creature: %s; haul: %d scans, %d species, %d data\n", scanned ? "yes" : "none in view", core::g_ticket.haul.scans, core::g_ticket.haul.species, (int)core::g_ticket.haul.data);
  core::g_ticket.haul.fish += 2; core::g_ticket.haul.bugs += 1;   // (as if landed and jarred)
  mp::hostCallShip();
  frames(70); worldSnap("g05_ship_called");
  frames(25); worldSnap("g06_beam_up");
  n = 0; while (core::worldBytes() != 0 && n < 400) { frames(1); n++; }
  check(core::worldBytes() == 0, "back in space: the planet's buffers went back");
  printf("  %s\n", sm::hostState());
  check(strcmp(core::audioProgram()->name, "space") == 0, "the sound switched back to space's");
  frames(5); spaceSnap("g07_back_in_space");
  // ---- the same world again: the same world
  printf("== the same world again\n");
  sm::hostTrip(false);
  n = 0; while (core::worldBytes() == 0 && n < 1500) { frames(1); n++; }
  check(core::g_ticket.worldKey == key, "the same world (same seed)");
  frames(40); worldSnap("g08_planet_again");
  mp::hostCallShip(); n = 0; while (core::worldBytes() != 0 && n < 600) { frames(1); n++; }
  // ---- flying another ship: it's that ship that comes back for you
  printf("== flying the Honeybee\n");
  sm::sheet().activeShip = sm::SHIP_HONEYBEE;
  sm::hostTrip(false);
  n = 0; while (core::worldBytes() == 0 && n < 1500) { frames(1); n++; }
  check(core::g_ticket.ship.px8 != nullptr && core::g_ticket.ship.px16 == nullptr, "the ticket carries the Honeybee's art (not the Mantis's)");
  frames(60); mp::hostCallShip(); frames(75); worldSnap("g08b_honeybee_called"); frames(25); worldSnap("g08c_honeybee_beam");
  n = 0; while (core::worldBytes() != 0 && n < 600) { frames(1); n++; }
  sm::sheet().activeShip = sm::SHIP_MANTIS;
  // ---- an ocean world
  printf("== an ocean world\n");
  sm::hostTrip(true);
  n = 0; while (core::worldBytes() == 0 && n < 1500) { frames(1); n++; }
  check(core::worldBytes() > 0 && core::g_ticket.to == core::W_SEA, "the director entered the sea");
  printf("  recipe: %s\n", core::g_ticket.recipe.typeName);
  check(strcmp(core::audioProgram()->name, "sea") == 0, "the sound switched to the sea's");
  frames(30); worldSnap("g09_sea_arrival");
  frames(200); worldSnap("g10_sea");
  sea::hostRecall();
  frames(40); worldSnap("g11_recall");
  n = 0; while (core::worldBytes() != 0 && n < 600) { frames(1); n++; }
  check(core::worldBytes() == 0, "back in space from the sea");
  frames(5); spaceSnap("g12_back_from_sea");
  printf("  %s\n", sm::hostState());
  printf("  logbook: %d worlds probed, %d species, %d data unsold\n", core::logbook().worldsProbed, core::logbook().speciesLogged, (int)core::logbook().data);
  check(core::logbook().worldsProbed >= 2, "both worlds are in the logbook");
  // ---- listen: space's sound (drive, layer, a gate, a probe, the beam down) into a WAV
  {
    printf("== space's sound\n");
    FILE *f = fopen("snaps/space_sound.wav", "wb");
    const int SR = core::AUDIO_SR, SEC = 14, N = SR * SEC;
    uint32_t hdr[11] = {0x46464952u, 36u + N * 2, 0x45564157u, 0x20746d66u, 16u, 0x00010001u, (uint32_t)SR, (uint32_t)SR * 2, 0x00100002u, 0x61746164u, (uint32_t)N * 2};
    fwrite(hdr, 4, 11, f);
    static int16_t buf[512];
    double sum = 0; int peak = 0, clip = 0;
    for (int done = 0; done < N; done += 512) {
      float sec = (float)done / SR;
      sm::SpaceCue &c = sm::g_spaceCue;
      c.t = 40.f + sec; c.throttle = sec < 6 ? 0.5f : 0.9f; c.speed = sec < 6 ? 0.45f : 0.85f; c.steady = 30.f + sec; c.layer = sec < 9 ? 0 : 2;
      c.body = sec > 3 && sec < 6 ? 0.8f : 0.f; c.beam = sec > 11 ? 0.7f : 0.f;
      if (done / 512 == (int)(2.0f * SR / 512)) sm::spaceSfx(sm::SSFX_PROBE);
      if (done / 512 == (int)(7.0f * SR / 512)) sm::spaceSfx(sm::SSFX_GATE);
      if (done / 512 == (int)(8.5f * SR / 512)) sm::spaceSfx(sm::SSFX_FIRE, 0.5f);
      if (done / 512 == (int)(11.0f * SR / 512)) sm::spaceSfx(sm::SSFX_BEAMDOWN);
      core::audioRender(buf, 512);
      for (int i = 0; i < 512; i++) { sum += (double)buf[i] * buf[i]; int a = abs(buf[i]); if (a > peak) peak = a; if (a > 32000) clip++; }
      fwrite(buf, 2, 512, f);
    }
    fclose(f);
    double rms = sqrt(sum / N);
    printf("  rms %.0f  peak %d  clipped %d samples\n", rms, peak, clip);
    check(rms > 300 && clip < SR / 10, "space has a voice (and doesn't clip)");
  }
  printf("%s\n", fails ? "FAILED" : "ALL OK");
  return fails ? 1 : 0;
}
