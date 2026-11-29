#pragma once
#include <stdint.h>
#include <stddef.h>
// Packed art (tools/art/pack.py): the older raw RGB565 / byte-per-pixel images, stored in flash run-length coded
// (through a palette when an image has 256 colours or fewer) and unpacked once, on first use, into PSRAM, where they
// stay. What comes out is byte for byte the original array (tools/host/art/artpack_test.cpp checks every one).
//   blob: kind (0 bytes, 1 16-bit through a palette, 2 16-bit values), palette size (16-bit), the palette (16-bit
//   each), then the run-length stream: a byte b < 0x80 is followed by b+1 literal symbols; b >= 0x80 by one symbol
//   repeated (b & 0x7F) + 3 times. Symbols are bytes (kinds 0, 1) or 16-bit (kind 2), little-endian.
namespace core {
const void* artUnpack(const uint8_t* blob, size_t outBytes);
// A packed image, unpacked once: `artOnce(slot, blob, bytes)` (slot: a static pointer of the caller's).
template <class T> inline const T* artOnce(const T*& slot, const uint8_t* blob, size_t bytes) {
    if (!slot) slot = (const T*)artUnpack(blob, bytes);
    return slot;
}
}
