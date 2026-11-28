#include "dsp.h"
#include "mem.h"
#include <stdlib.h>
#include <string.h>

namespace dsp {

float* SINE = nullptr;                    // 1025 entries, made at init in internal RAM (static RAM is tight)

void init() {
    if (!SINE) SINE = (float*)core::memFast(1025 * sizeof(float));
    for (int i = 0; i <= 1024; i++) SINE[i] = sinf(TWO_PI_F * i / 1024.f);
}

bool Reverb::begin() {
    ok = true;
    for (int j = 0; j < 4; j++) { line[j] = (float*)core::memFast(len[j] * sizeof(float)); if (!line[j]) ok = false; }
    for (int j = 0; j < 2; j++) { ap[j] = (float*)core::memFast(apLen[j] * sizeof(float)); if (!ap[j]) ok = false; }
    return ok;
}

bool DubDelay::begin(int samples) {
    buf = (int16_t*)core::memFast(samples * sizeof(int16_t));
    size = cap = buf ? samples : 0;
    return buf != nullptr;
}

}
