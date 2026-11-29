#pragma once
// The pilot's logbook: exploration that survives anything (it rides in the escape pod with the license).
// Probing a world, scanning a creature, landing a fish, jarring a bug: each new thing logged earns
// exploration data, sold at any station or outpost board. Every world shares it.
#include <stdint.h>

namespace core {

struct WorldEntry {               // a world probed: what the journal shows
    char name[20];
    char type[20];
    uint32_t seed;
    uint8_t kind, life;
    uint8_t land[3], sea[3];
    uint16_t species;             // creatures logged down there
    uint8_t visits;
};

struct Credit {                   // a species two pilots logged together, the most recent first
    uint32_t key;                 // the species (world ^ kind), as logSpecies keys it
    char name[20];                // "XANVI CLIMBER"
    char found[12], confirmed[12];   // callsigns; confirmed is empty until the second pilot scans it too
};

struct Logbook {
    uint32_t magic;
    uint32_t data;                // unsold exploration data (credits)
    uint32_t dataSold;            // lifetime
    uint16_t worldsProbed, speciesLogged, fishLanded, bugsJarred;
    uint8_t worldN;
    WorldEntry world[10];         // the most recent first
    uint8_t speciesN;
    uint32_t species[96];         // keys of species already logged (world seed ^ kind)
    // (added later: an older logbook loads with these empty)
    uint8_t creditN;
    Credit credit[12];            // species logged with another pilot (signals): who found it, who confirmed it
};

void logbookLoad();
void logbookSave();
Logbook& logbook();

// First probe of this world? Logs it, earns its value; false if already probed (no pay twice).
bool logWorld(const char* name, const char* type, uint32_t seed, uint8_t kind, uint8_t life,
              const uint8_t land[3], const uint8_t sea[3], uint16_t value);
WorldEntry* logFindWorld(uint32_t seed);
// A creature scanned / fish landed / bug jarred. Returns the data earned (more for one never logged before).
uint32_t logSpecies(uint32_t worldSeed, uint32_t speciesKey, uint16_t baseValue, bool* fresh);
uint32_t logSellData();
// Two pilots, one species: note who found it and (when the second scans it too) who confirmed it.
void logCredit(uint32_t worldSeed, uint32_t speciesKey, const char* name, const char* found, const char* confirmed);
const Credit* logCreditFor(uint32_t worldSeed, uint32_t speciesKey);           // everything unsold: returns credits

}
