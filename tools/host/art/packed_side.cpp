// The packed art, unpacked (what the game uses now): the other side, and the check.
#include <stdio.h>
#include <string.h>
#include "../../../src/core/artpack.h"
#include "../../../src/space/ship_art.h"
#include "../../../src/space/mantis_body_icon.h"
#include "../../../src/space/mantis_pod_icon.h"
#include "../../../src/space/pilot_helmet_art.h"
#include "../../../src/space/logos_art.h"
#include "../../../src/space/equipment_art.h"
#include "../../../src/space/ships_art.h"
#include "../../../src/planet/jar_art.h"
namespace raw { struct Item { const char* name; const void* p; size_t n; }; extern Item ITEMS[]; extern int N_ITEMS; }
int main() {
    const void* got[] = {SHIP_ART, MANTIS_BODY_ICON, MANTIS_POD_ICON, PILOT_HELMET, LOGOS, EQUIP, SHIP_FALCOR_PX, SHIP_HONEYBEE_PX,
                         SHIP_MALTESE_PX, SHIP_GHOST_PX, JAR_BACK_565, JAR_BACK_a, JAR_FRONT_565, JAR_FRONT_a};
    const ShipArt* recs[] = {&SHIP_FALCOR_get(), &SHIP_HONEYBEE_get(), &SHIP_MALTESE_get(), &SHIP_GHOST_get()};
    int fails = 0;
    for (int i = 0; i < raw::N_ITEMS; i++) {
        const raw::Item& it = raw::ITEMS[i];
        bool ok;
        if (i < 14) ok = got[i] && memcmp(got[i], it.p, it.n) == 0;
        else {                                                 // a ship record: the same size, palette and pixels
            const ShipArt* a = recs[i - 14]; const ShipArt* b = (const ShipArt*)it.p;
            ok = a->w == b->w && a->h == b->h && memcmp(a->pal, b->pal, sizeof a->pal) == 0 && memcmp(a->px, b->px, (size_t)a->w * a->h) == 0;
        }
        printf("%s %s\n", ok ? "ok  " : "FAIL", it.name);
        fails += !ok;
    }
    printf(fails ? "artpack: FAILED\n" : "artpack: ALL OK (every image unpacks to its original bytes)\n");
    return fails != 0;
}
