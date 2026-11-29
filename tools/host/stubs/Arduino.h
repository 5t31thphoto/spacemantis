#pragma once
// Host stand-in for the Arduino core: just what the firmware touches. Each harness defines the clock.
#include "esp_sdk_macros.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
uint32_t millis();
uint32_t micros();
void delay(uint32_t ms);
uint32_t esp_random();
inline void *ps_calloc(size_t n, size_t sz) { return calloc(n, sz); }
struct EspClass { uint64_t getEfuseMac() { const char *e = getenv("SM_DEVICE"); return 0x1234567890ABull + (e ? (uint64_t)atoi(e) << 24 : 0); } };   // (two-device tests: each its own callsign)
extern EspClass ESP;
