#!/bin/sh
# Static RAM budget, then the soak (a bot pilot flies the real firmware loop). No ESP32 needed.
"$(dirname "$0")/ramcheck.sh" || exit 1
set -e
cd "$(dirname "$0")"
S=../../../src/sea
SRCS="$(ls $S/*.cpp | grep -v main.cpp | tr '\n' ' ') $(ls ../../../src/core/*.cpp | tr '\n' ' ')"
g++ -std=gnu++17 -O2 -fno-math-errno -DHOST -Wall -Wno-unused-function -I../stubs -I$S -I. soak.cpp $SRCS -o soak 2>&1 | grep -v Serial | grep -E "error|warning" || true
for t in tilt stress; do g++ -std=gnu++17 -O2 -fno-math-errno -DHOST -w -I../stubs -I$S -I. $t.cpp $SRCS -o $t; done
./tilt
./stress | grep -E "baseline|worst|SLOW"
./soak ${1:-10}
rm -f soak tilt stress
