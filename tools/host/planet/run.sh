#!/bin/sh
# static RAM budget first: the ESP32 linker overflows if big buffers are static
# fishing: the fight's balance per tier and play style (fast), then the flow end to end
g++ -std=gnu++17 -O2 -DHOST -I"$(dirname "$0")"/../stubs -I"$(dirname "$0")"/../../../src/planet "$(dirname "$0")"/fishsim.cpp "$(dirname "$0")"/../../../src/planet/fishing.cpp "$(dirname "$0")"/../../../src/planet/fishgen.cpp "$(dirname "$0")"/../../../src/planet/bugs.cpp "$(dirname "$0")"/../../../src/planet/universe.cpp "$(dirname "$0")"/../../../src/planet/journey.cpp "$(dirname "$0")"/../../../src/core/noise.cpp "$(dirname "$0")"/../../../src/core/mem.cpp "$(dirname "$0")"/../stubs/host_min.cpp -o /tmp/fishsim && /tmp/fishsim || exit 1
# the locked .mg image format, byte for byte
g++ -std=gnu++17 -O2 "$(dirname "$0")/mgtest.cpp" "$(dirname "$0")/../../../src/planet/mgimage.cpp" -o /tmp/mgtest && /tmp/mgtest || exit 1
# Build the firmware on a desktop compiler against tools/host/stubs and soak the walking logic.
# No ESP32 needed.
set -e
cd "$(dirname "$0")"
S=../../../src/planet
SRCS="$(ls $S/*.cpp | grep -v main.cpp | tr '\n' ' ') $(ls ../../../src/core/*.cpp | tr '\n' ' ')"
g++ -std=gnu++17 -O2 -DHOST -Wall -Wno-unused-function -I../stubs -I$S walktest.cpp $SRCS -o walktest
for seed in 1 2 3 4 5 6; do ./walktest $seed ${1:-2}; done
rm -f walktest
# fishing end to end (cast, bite, strike, fight, land, miss, turn away, no water)
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. fishtest.cpp $SRCS -o /tmp/fishtest
rm -rf sdcard && /tmp/fishtest
# the catch wall: logged catches drawn from the log, paging, opening a trophy, read back at boot
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. walltest.cpp $SRCS -o /tmp/walltest
rm -rf sdcard && /tmp/walltest && rm -rf sdcard
# frame-rate caches must be exact: the same moment cold and warm, every pixel identical
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. cachetest.cpp $SRCS -o /tmp/cachetest
/tmp/cachetest
# quality soaks: placement in all 17 biomes, way-finding in all 8 directions
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. soak.cpp $SRCS -o /tmp/soak
/tmp/soak
# drag to align: sliding the world back into line teaches the drift tracker
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. aligntest.cpp $SRCS -o /tmp/aligntest
/tmp/aligntest
# the sun's arc reads as the time of day (east at dawn, out of view through the middle of the day, west at dusk)
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. suntest.cpp $SRCS -o /tmp/suntest
/tmp/suntest
# the bug jar: opens over the scene, bugs alive inside, tap a bug for bait or the lure, closes cleanly
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. jartest.cpp $SRCS -o /tmp/jartest
rm -rf sdcard && /tmp/jartest && rm -rf sdcard
# golden frames: optimizations must not change a single pixel (59 scenes; and both display pipelines agree)
g++ -std=gnu++17 -O2 -fno-math-errno -DHOST -I../stubs -I$S -I. golden.cpp $SRCS -o /tmp/golden
rm -rf sdcard && MANTIS_FIXED_DATE="2026-01-01 12:00" /tmp/golden && rm -rf sdcard
# drift: a trembling hand mustn't wander, and slow deliberate turns mustn't be eaten as "bias"
g++ -std=gnu++17 -O2 -DHOST -I../stubs -include ../stubs/Arduino.h -I$S driftbench.cpp $S/sim.cpp -o /tmp/driftbench
/tmp/driftbench 24
# frame-rate independence: walking, turning and the day clock are the same at 20 and 40 fps
g++ -std=gnu++17 -O2 -fno-math-errno -DHOST -I../stubs -I$S -I. ratetest.cpp $SRCS -o /tmp/ratetest
rm -rf sdcard && /tmp/ratetest && rm -rf sdcard
# creature mods from the SD card: valid files taken, broken ones skipped, the rest built-in
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. modtest.cpp $SRCS -o /tmp/modtest
rm -rf sdcard && /tmp/modtest
# Mantis Sprite Studio core: templates round-trip exactly, swatches round-trip
python3 ../../planet/sprites/test_spritelib.py
