#!/bin/sh
# Build and soak the firmware logic on a desktop compiler. No ESP32 needed.
set -e
cd "$(dirname "$0")"
S=../../../src/space
g++ -std=gnu++17 -DHOST -O2 -I../stubs -I$S harness.cpp \
  $(ls $S/*.cpp | grep -v -e main.cpp -e espnow) sig_transport_udp.cpp ../../../src/core/*.cpp \
  -o harness
for seed in 1 2 3 4 5 6; do ./harness $seed ${1:-2}; done
