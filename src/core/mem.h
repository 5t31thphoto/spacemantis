#pragma once
#include <stdlib.h>
#include <string.h>
#include <new>
#ifndef HOST
#include <esp_heap_caps.h>
#endif
// Runtime buffers (shared by every mode). The ESP32's static RAM segment is small (the linker overflows if big arrays are
// declared static), so large buffers are allocated once at runtime instead:
//   memSlow: big, rarely touched -> PSRAM first
//   memFast: on a hot path       -> internal RAM first
namespace core {
#ifdef HOST
extern size_t g_hostFast, g_hostSlow;   // (desktop: what memFast / memSlow have handed out, for the footprint probe)
void hostMemTrace(size_t n, bool fast, void* caller) __attribute__((weak));
#endif
inline void* memSlow(size_t n) {
#ifdef HOST
    g_hostSlow += n; if (hostMemTrace) hostMemTrace(n, false, __builtin_return_address(0));
    return calloc(1, n);
#else
    void* p = heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : calloc(1, n);
#endif
}
inline void* memFast(size_t n) {
#ifdef HOST
    g_hostFast += n; if (hostMemTrace) hostMemTrace(n, true, __builtin_return_address(0));
    return calloc(1, n);
#else
    void* p = heap_caps_calloc(1, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    return p ? p : heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
}
}

// World buffers: only one world is on screen at a time, so the planet's and the sea's big arrays live on the heap
// while that world runs and go back when it's left. worldAlloc() fills *slot once (zeroed) and remembers it;
// worldRelease() frees them all and sets each slot back to nullptr, so the next visit starts fresh.
namespace core {
void* worldAlloc(void** slot, size_t bytes, bool fast);
template <class T> inline T* worldArray(T*& slot, size_t n, bool fast) { return (T*)worldAlloc((void**)&slot, sizeof(T) * n, fast); }
void worldRelease();
size_t worldBytes();          // what the current world holds
// Lots of small things for the world's lifetime (creature sprites, ...): carved from chunks, all freed by worldRelease.
// Nothing clears the caller's pointers, so they must be rebuilt on the next visit (every world's init does).
void* worldTake(size_t bytes, bool fast);
template <class T> inline T* worldNew(T*& slot, bool fast) {   // one object for the world's lifetime, constructed
    if (slot) return slot;
    void* p = worldAlloc((void**)&slot, sizeof(T), fast);
    return p ? new (p) T() : nullptr;
}
}
