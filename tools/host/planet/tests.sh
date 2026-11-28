#!/bin/sh
# Look check: scripted walks at different times of day -> snaps/sheet.png
set -e
cd "$(dirname "$0")"
S=../../../src/planet
SRCS="$(ls $S/*.cpp | grep -v main.cpp | tr '\n' ' ') $(ls ../../../src/core/*.cpp | tr '\n' ' ')"
g++ -std=gnu++17 -O2 -DHOST -Wall -Wno-unused-function -I../stubs -I$S snap.cpp $SRCS -o snap
rm -rf snaps; mkdir -p snaps
./snap
python3 render.py
rm -f snap
