#!/bin/sh
# Every packed image unpacks to the original bytes (tools/art/raw holds the originals).
cd "$(dirname "$0")"
g++ -std=gnu++17 -O1 -w -DHOST -I../stubs raw_side.cpp packed_side.cpp ../../../src/core/artpack.cpp ../../../src/core/mem.cpp -o /tmp/artpack_test && /tmp/artpack_test
