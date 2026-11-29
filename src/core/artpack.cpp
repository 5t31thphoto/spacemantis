#include "artpack.h"
#include "mem.h"

namespace core {
const void* artUnpack(const uint8_t* z, size_t outBytes) {
    uint8_t* out = (uint8_t*)memSlow(outBytes);
    if (!out) return nullptr;
    uint8_t kind = z[0];
    unsigned np = z[1] | (z[2] << 8);
    const uint8_t* pal = z + 3;
    const uint8_t* p = pal + np * 2;
    size_t o = 0;
    if (kind == 0) {
        while (o < outBytes) {
            uint8_t b = *p++;
            if (b < 0x80) { unsigned n = b + 1u; memcpy(out + o, p, n); p += n; o += n; }
            else { unsigned n = (b & 0x7Fu) + 3u; memset(out + o, *p++, n); o += n; }
        }
    } else {
        uint16_t* o16 = (uint16_t*)out; size_t n16 = outBytes / 2;
        auto sym = [&](void) -> uint16_t {
            if (kind == 1) { uint8_t i = *p++; return (uint16_t)(pal[i * 2] | (pal[i * 2 + 1] << 8)); }
            uint16_t v = (uint16_t)(p[0] | (p[1] << 8)); p += 2; return v;
        };
        while (o < n16) {
            uint8_t b = *p++;
            if (b < 0x80) { unsigned n = b + 1u; for (unsigned k = 0; k < n; k++) o16[o++] = sym(); }
            else { unsigned n = (b & 0x7Fu) + 3u; uint16_t v = sym(); for (unsigned k = 0; k < n; k++) o16[o++] = v; }
        }
    }
    return out;
}
}
