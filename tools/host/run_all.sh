#!/bin/sh
# Every desktop test of the game, in one go (CI runs this before building the firmware).
#   devcheck   every source down its device path (HOST undefined), syntax only
#   artpack    every packed image unpacks to its original bytes
#   game       the whole firmware through the director: space -> planet -> space -> sea -> space
#   memprobe   the heap, world by world, and a leak guard over many trips
#   duoland    two copies of the whole game in one shared sky (signals): landing from it, alone and together
#   planet     MantisPlanet's golden frames (59 scenes, pixel-identical to the reference) and its suite
#   sea        Seadiver's suite (tilt, stress, a short soak)
#   space      SpaceMantis's regression tests and soak
# usage: run_all.sh [quick]    (quick: devcheck, game, planet goldens, space tests)
cd "$(dirname "$0")"
set -e
sh devcheck.sh
sh art/artpack_test.sh | tail -n 1
sh game/run.sh
sh game/memprobe.sh | tail -n 2
sh game/duoland.sh > /tmp/duoland.out || { cat /tmp/duoland.out; exit 1; }; tail -n 2 /tmp/duoland.out
if [ "$1" = quick ]; then
  (cd planet && S=../../../src/planet && g++ -std=gnu++17 -O2 -fno-math-errno -DHOST -w -I../stubs -I$S -I. golden.cpp $(ls $S/*.cpp | grep -v main.cpp) ../../../src/core/*.cpp -o /tmp/golden && rm -rf sdcard && MANTIS_FIXED_DATE="2026-01-01 12:00" /tmp/golden | tail -n 3)
  sh space/tests.sh | tail -n 3
else
  sh planet/run.sh
  sh sea/run.sh
  sh space/tests.sh
  sh space/run.sh 2
fi
echo "ALL DESKTOP TESTS PASSED"
