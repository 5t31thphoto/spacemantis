// The host side of the whole game (shared by game.cpp and film.cpp): the stubs' storage, a clock, NVS in memory.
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
namespace sm { void hostTrip(bool ocean); void hostApproach(bool ocean, float fromR); const char *hostState(); float hostTransitT();
  void hostCommission(); void hostJoinMeeting(); bool hostRemoteBeam(); int hostSharedWorld(char *name, int n); int hostShipsIFly(); float hostShipX(int k);
  void hostTripShared(); bool hostSharedOcean(); void hostSpawnTraveler(); void hostFaceRemote(); }
namespace mp { void hostCallShip(); bool hostScanAny(); const char* hostScanState(); }
namespace sea { void hostRecall(); }

