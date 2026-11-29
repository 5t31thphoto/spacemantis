#include "mem.h"
#include <stdint.h>

namespace core {

#ifdef HOST
size_t g_hostFast = 0, g_hostSlow = 0;
#endif
static constexpr int MAX_SLOTS = 64;
static void** s_slot[MAX_SLOTS];
static size_t s_bytes[MAX_SLOTS];
static bool s_fast[MAX_SLOTS];
static int s_n = 0;

static void memFree(void* p) {
#ifdef HOST
    free(p);
#else
    heap_caps_free(p);
#endif
}

// the world's arena: chunks of 8 KB (or one of its own for anything big), a list per kind of RAM
struct Chunk { Chunk* next; size_t used, cap; };
static Chunk* s_arena[2] = {nullptr, nullptr};
static size_t s_arenaBytes = 0;
static constexpr size_t CHUNK = 8192;
void* worldTake(size_t bytes, bool fast) {
    bytes = (bytes + 7) & ~(size_t)7;
    Chunk*& head = s_arena[fast ? 1 : 0];
    if (!head || head->used + bytes > head->cap) {
        size_t cap = bytes > CHUNK / 2 ? bytes : CHUNK;
        Chunk* c = (Chunk*)(fast ? memFast(sizeof(Chunk) + cap) : memSlow(sizeof(Chunk) + cap));
        if (!c) return nullptr;
        c->cap = cap; c->used = 0; s_arenaBytes += sizeof(Chunk) + cap;
        if (bytes > CHUNK / 2 && head) { c->next = head->next; head->next = c; }   // a big one: behind the open chunk
        else { c->next = head; head = c; }
        c->used = bytes;
        return (uint8_t*)(c + 1);
    }
    void* p = (uint8_t*)(head + 1) + head->used;
    head->used += bytes;
    return p;
}

void* worldAlloc(void** slot, size_t bytes, bool fast) {
    if (*slot) return *slot;
    void* p = fast ? memFast(bytes) : memSlow(bytes);
    if (!p) return nullptr;
    *slot = p;
    if (s_n < MAX_SLOTS) { s_slot[s_n] = slot; s_bytes[s_n] = bytes; s_fast[s_n] = fast; s_n++; }
    else { memFree(p); *slot = nullptr; return nullptr; }   // (can't promise to give it back: refuse rather than leak)
    return p;
}

void worldRelease() {
    for (int k = 0; k < 2; k++) {
        while (Chunk* c = s_arena[k]) {
            s_arena[k] = c->next;
#ifdef HOST
            (k ? g_hostFast : g_hostSlow) -= sizeof(Chunk) + c->cap;
#endif
            memFree(c);
        }
    }
    s_arenaBytes = 0;
    for (int i = 0; i < s_n; i++) {
        if (*s_slot[i]) {
#ifdef HOST
            free(*s_slot[i]);
            (s_fast[i] ? g_hostFast : g_hostSlow) -= s_bytes[i];
#else
            heap_caps_free(*s_slot[i]);
#endif
            *s_slot[i] = nullptr;
        }
    }
    s_n = 0;
}

#ifdef HOST
int hostWorldSlots() { return s_n; }
#endif
size_t worldBytes() { size_t t = s_arenaBytes; for (int i = 0; i < s_n; i++) t += s_bytes[i]; return t; }

}
