#!/bin/sh
# Look check: every biome and its creatures -> snaps/sheet.png   (./tests.sh audio: also snaps/audio_*.wav)
set -e
cd "$(dirname "$0")"
S=../../../src/sea
SRCS="$(ls $S/*.cpp | grep -v main.cpp | tr '\n' ' ') $(ls ../../../src/core/*.cpp | tr '\n' ' ')"
g++ -std=gnu++17 -O2 -fno-math-errno -DHOST -Wall -Wno-unused-function -I../stubs -I$S -I. snap.cpp $SRCS -o snap 2>&1 | grep -v "Serial" | grep -E "error|warning" || true
rm -rf snaps; mkdir -p snaps
./snap $1
python3 render.py
rm -f snap
