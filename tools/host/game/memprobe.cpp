// The footprint, world by world: what each part of the game holds on the heap (internal "fast" RAM vs PSRAM "slow")
// as the director goes space -> planet -> space -> sea -> space, and what the static segment holds.
#include "host_game.inc"
#include <malloc.h>
static void frames(int n) { for (int i = 0; i < n; i++) { g_us += 33000; loop(); M5.BtnA.clear(); } }
static size_t heapLive() { return mallinfo2().uordblks; }
static size_t base = 0;
namespace core { int hostWorldSlots(); }
static void row(const char *where) {
  printf("  %-26s fast %7zu  slow %7zu  world %7zu  heap(all) %8zu  slots %d\n", where, core::g_hostFast, core::g_hostSlow, core::worldBytes(), heapLive() - base, core::hostWorldSlots());
}
int main() {
  base = heapLive();
  setup(); frames(40);
  printf("footprint probe (bytes)\n");
  row("space, after boot");
  sm::hostTrip(false); int n = 0; while (core::worldBytes() == 0 && n++ < 1500) frames(1);
  frames(60); row("on a planet");
  mp::hostCallShip(); n = 0; while (core::worldBytes() != 0 && n++ < 600) frames(1);
  frames(90); row("back in space");
  sm::hostTrip(true); n = 0; while (core::worldBytes() == 0 && n++ < 1500) frames(1);
  frames(60); row("in the sea");
  sea::hostRecall(); n = 0; while (core::worldBytes() != 0 && n++ < 600) frames(1);
  frames(90); row("back in space again");
  sm::hostTrip(false); n = 0; while (core::worldBytes() == 0 && n++ < 1500) frames(1);
  frames(60); row("a planet again");
  // many trips: nothing should creep
  size_t first = 0;
  for (int k = 0; k < 8; k++) {
    bool ocean = k & 1;
    sm::hostTrip(ocean); n = 0; while (core::worldBytes() == 0 && n++ < 1500) frames(1);
    frames(30);
    if (ocean) sea::hostRecall(); else mp::hostCallShip();
    n = 0; while (core::worldBytes() != 0 && n++ < 600) frames(1);
    frames(30);
    if (k == 1) first = heapLive();
  }
  long creep = (long)heapLive() - (long)first;
  row("after 8 more trips");
  printf("  heap creep over the last 6 trips: %ld bytes (%s)\n", creep, creep < 8192 ? "ok" : "LEAK");
  return creep < 8192 ? 0 : 1;
}
