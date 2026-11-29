// The raw art, as it was (tools/art/raw): one side of the packed-art check.
#include <stdint.h>
#include <stddef.h>
namespace raw {
#include "../../art/raw/ship_art.h"
#include "../../art/raw/mantis_body_icon.h"
#include "../../art/raw/mantis_pod_icon.h"
#include "../../art/raw/pilot_helmet_art.h"
#include "../../art/raw/logos_art.h"
#include "../../art/raw/equipment_art.h"
#include "../../art/raw/ships_art.h"
#include "../../art/raw/jar_art.h"
struct Item { const char* name; const void* p; size_t n; };
Item ITEMS[] = {
    {"SHIP_ART", SHIP_ART, sizeof SHIP_ART}, {"MANTIS_BODY_ICON", MANTIS_BODY_ICON, sizeof MANTIS_BODY_ICON},
    {"MANTIS_POD_ICON", MANTIS_POD_ICON, sizeof MANTIS_POD_ICON}, {"PILOT_HELMET", PILOT_HELMET, sizeof PILOT_HELMET},
    {"LOGOS", LOGOS, sizeof LOGOS}, {"EQUIP", EQUIP, sizeof EQUIP},
    {"SHIP_FALCOR_PX", SHIP_FALCOR_PX, sizeof SHIP_FALCOR_PX}, {"SHIP_HONEYBEE_PX", SHIP_HONEYBEE_PX, sizeof SHIP_HONEYBEE_PX},
    {"SHIP_MALTESE_PX", SHIP_MALTESE_PX, sizeof SHIP_MALTESE_PX}, {"SHIP_GHOST_PX", SHIP_GHOST_PX, sizeof SHIP_GHOST_PX},
    {"JAR_BACK_565", JAR_BACK_565, sizeof JAR_BACK_565}, {"JAR_BACK_a", JAR_BACK_a, sizeof JAR_BACK_a},
    {"JAR_FRONT_565", JAR_FRONT_565, sizeof JAR_FRONT_565}, {"JAR_FRONT_a", JAR_FRONT_a, sizeof JAR_FRONT_a},
    {"SHIP_FALCOR (record)", &SHIP_FALCOR, 0}, {"SHIP_HONEYBEE (record)", &SHIP_HONEYBEE, 0}, {"SHIP_MALTESE (record)", &SHIP_MALTESE, 0}, {"SHIP_GHOST (record)", &SHIP_GHOST, 0},
};
int N_ITEMS = sizeof ITEMS / sizeof ITEMS[0];
}
