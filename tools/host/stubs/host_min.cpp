// The smallest host runtime, for tools that link the firmware's modules without a harness (a clock that only
// moves when asked, a silent M5, a fixed random stream).
#include "M5Unified.h"
static uint64_t g_minUs = 1000000;
uint32_t millis() { return (uint32_t)(g_minUs / 1000); }
uint32_t micros() { return (uint32_t)g_minUs; }
void delay(uint32_t ms) { g_minUs += (uint64_t)ms * 1000; }
uint32_t esp_random() { static uint32_t x = 0x9E3779B9u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
M5Class M5;
EspClass ESP;
M5Canvas* g_hostLastCanvas = nullptr;
void M5Class::update() {}
void hostLog(const char*, ...) {}
