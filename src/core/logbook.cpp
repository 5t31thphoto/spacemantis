#include "logbook.h"
#include "noise.h"
#include <string.h>
#include <stdio.h>
#ifndef HOST
#include <Preferences.h>
#endif

namespace core {

static constexpr uint32_t MAGIC = 0x4C4F4731u;   // "LOG1"
static Logbook s_log;
Logbook& logbook() { return s_log; }

void logbookLoad() {
    memset(&s_log, 0, sizeof s_log);
    s_log.magic = MAGIC;
#ifndef HOST
    Preferences p;
    if (p.begin("mantis", true)) {
        if (p.getBytesLength("log") == sizeof(Logbook)) {
            Logbook tmp;
            p.getBytes("log", &tmp, sizeof tmp);
            if (tmp.magic == MAGIC) s_log = tmp;
        }
        p.end();
    }
#endif
}

void logbookSave() {
#ifndef HOST
    Preferences p;
    if (p.begin("mantis", false)) { p.putBytes("log", &s_log, sizeof s_log); p.end(); }
#endif
}

WorldEntry* logFindWorld(uint32_t seed) {
    for (int i = 0; i < s_log.worldN; i++) if (s_log.world[i].seed == seed) return &s_log.world[i];
    return nullptr;
}

bool logWorld(const char* name, const char* type, uint32_t seed, uint8_t kind, uint8_t life,
              const uint8_t land[3], const uint8_t sea[3], uint16_t value) {
    if (WorldEntry* w = logFindWorld(seed)) {               // known: to the top of the list, no pay
        WorldEntry keep = *w;
        int i = (int)(w - s_log.world);
        memmove(&s_log.world[1], &s_log.world[0], sizeof(WorldEntry) * i);
        s_log.world[0] = keep;
        return false;
    }
    int n = s_log.worldN < 10 ? s_log.worldN : 9;
    memmove(&s_log.world[1], &s_log.world[0], sizeof(WorldEntry) * n);
    WorldEntry& e = s_log.world[0];
    memset(&e, 0, sizeof e);
    snprintf(e.name, sizeof e.name, "%s", name);
    snprintf(e.type, sizeof e.type, "%s", type);
    e.seed = seed; e.kind = kind; e.life = life;
    memcpy(e.land, land, 3); memcpy(e.sea, sea, 3);
    if (s_log.worldN < 10) s_log.worldN++;
    s_log.worldsProbed++;
    s_log.data += value;
    logbookSave();
    return true;
}

uint32_t logSpecies(uint32_t worldSeed, uint32_t speciesKey, uint16_t baseValue, bool* fresh) {
    uint32_t key = hash32(worldSeed ^ (speciesKey * 0x9E3779B1u));
    bool isNew = true;
    for (int i = 0; i < s_log.speciesN; i++) if (s_log.species[i] == key) { isNew = false; break; }
    uint32_t pay = isNew ? baseValue : baseValue / 5;
    if (isNew) {
        if (s_log.speciesN < 96) s_log.species[s_log.speciesN++] = key;
        else { memmove(&s_log.species[0], &s_log.species[1], sizeof(uint32_t) * 95); s_log.species[95] = key; }
        s_log.speciesLogged++;
        if (WorldEntry* w = logFindWorld(worldSeed)) w->species++;
    }
    s_log.data += pay;
    if (fresh) *fresh = isNew;
    logbookSave();
    return pay;
}

uint32_t logSellData() {
    uint32_t d = s_log.data;
    s_log.dataSold += d;
    s_log.data = 0;
    logbookSave();
    return d;
}

}
