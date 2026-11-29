// The film: every frame of a trip down by hand and back up, through the real firmware loop (the director, all three
// worlds). No verbs and no autopilot: the pilot pushes the slider to full and flies straight at a world until its
// surface takes them, then the beam-down, the planet, Hold A to call the ship, the beam back up, and space again.
// Frames go to film/NNNN.log (space, draw logs) or film/NNNN.ppm (the planet); tools/host/game/film.sh makes the video.
#include "host_game.inc"
#include "../../../src/core/input.h"
#include "../../../src/core/settings.h"

static int g_n = 0;
static const char *g_phase = "";
static FILE *g_phases = nullptr;
static void shot() {   // one frame of the game, kept
  bool space = core::worldBytes() == 0;
  char p[64];
  if (space) { snprintf(p, sizeof p, "film/%04d.log", g_n); g_log = fopen(p, "w"); }
  g_us += 33000; loop();
  M5.BtnA.clear(); M5.BtnB.clear(); M5.BtnC.clear();
  if (space) { fclose(g_log); g_log = nullptr; }
  if (!space || core::worldBytes() != 0) {   // the planet's frame (or the first frame of it)
    if (space) { char q[64]; snprintf(q, sizeof q, "film/%04d.log", g_n); remove(q); }
    snprintf(p, sizeof p, "film/%04d.ppm", g_n);
    FILE *f = fopen(p, "wb"); fprintf(f, "P6\n320 240\n255\n");
    static uint16_t row[320];
    for (int y = 0; y < 240; y++) { core::compositeRow(y, row); for (int x = 0; x < 320; x++) { uint16_t v = row[x]; uint8_t c[3] = {(uint8_t)((v >> 8) & 0xF8), (uint8_t)((v >> 3) & 0xFC), (uint8_t)((v << 3) & 0xF8)}; fwrite(c, 1, 3, f); } }
    fclose(f);
  }
  fprintf(g_phases, "%04d %s\n", g_n, g_phase);
  g_n++;
}

int main(int argc, char **argv) {
  bool ocean = argc > 1 && !strcmp(argv[1], "ocean");
  ::mkdir("film", 0755);
  g_phases = fopen("film/phases.txt", "w");
  setup();
  if (getenv("COCKPIT")) core::settingViewSave("sub", 1);   // the sub flown from its cockpit
  for (int i = 0; i < 40; i++) { g_us += 33000; loop(); }   // boot, settle, the stick takes its neutral
  sm::hostApproach(ocean, 2.6f);
  for (int i = 0; i < 3; i++) { g_us += 33000; loop(); }
  // the pilot's thumb: the slider to the top (boost), and let go
  g_phase = "flying down by hand";
  M5.Touch.down = true; M5.Touch.x = core::SLIDER_X; M5.Touch.y = core::SLIDER_Y0 + 60;
  for (int i = 0; i < 4; i++) { M5.Touch.y -= 15; shot(); }
  M5.Touch.down = false; shot(); M5.Touch.d = TouchDetail();
  int guard = 0;
  while (core::worldBytes() == 0 && guard++ < 1500) {
    if (strstr(sm::hostState(), "descent=2")) g_phase = ocean ? "deploying the sub" : "beaming down";
    if (strstr(sm::hostState(), "descent=2") && sm::hostTransitT() > 3.25f) g_phase = "riding the beam down";
    shot();
  }
  printf("down after %d frames (%.1f s)\n", g_n, g_n / 30.f);
  g_phase = "on the surface";
  for (int i = 0; i < 100; i++) shot();
  g_phase = ocean ? "hold A: recall" : "hold A: call the ship";
  if (ocean) sea::hostRecall(); else mp::hostCallShip();
  guard = 0;
  while (core::worldBytes() != 0 && guard++ < 600) shot();
  g_phase = "riding the beam up";
  for (int i = 0; i < 400 && strstr(sm::hostState(), "descent=3"); i++) shot();
  g_phase = "back in space";
  for (int i = 0; i < 140; i++) shot();
  printf("%d frames (%.1f s)\n%s\n", g_n, g_n / 30.f, sm::hostState());
  fclose(g_phases);
  return 0;
}
