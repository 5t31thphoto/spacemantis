#include "mem.h"

namespace core {

static constexpr int MAX_SLOTS = 48;
static void** s_slot[MAX_SLOTS];
static size_t s_bytes[MAX_SLOTS];
static int s_n = 0;

void* worldAlloc(void** slot, size_t bytes, bool fast) {
    if (*slot) return *slot;
    void* p = fast ? memFast(bytes) : memSlow(bytes);
    if (!p) return nullptr;
    *slot = p;
    if (s_n < MAX_SLOTS) { s_slot[s_n] = slot; s_bytes[s_n] = bytes; s_n++; }
    return p;
}

void worldRelease() {
    for (int i = 0; i < s_n; i++) {
        if (*s_slot[i]) {
#ifdef HOST
            free(*s_slot[i]);
#else
            heap_caps_free(*s_slot[i]);
#endif
            *s_slot[i] = nullptr;
        }
    }
    s_n = 0;
}

size_t worldBytes() { size_t t = 0; for (int i = 0; i < s_n; i++) t += s_bytes[i]; return t; }

}
