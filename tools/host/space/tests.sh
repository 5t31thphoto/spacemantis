#!/bin/sh
# Focused regression tests (desktop compiler only). See run.sh for the long soak.
set -e
cd "$(dirname "$0")"
S=../../../src/space
SRCS="$(ls $S/*.cpp | grep -v -e main.cpp -e espnow | tr '\n' ' ') sig_transport_udp.cpp $(ls ../../../src/core/*.cpp | tr '\n' ' ')"
g++ -std=gnu++17 -DHOST -O1 -I../stubs -I$S duo.cpp $SRCS -o duo 2>&1 | grep -E "error" || true
for t in jobtest heretest atlastest hubtest startest outposttest upgradetest turbtest servicetest shiptest specialtytest alientest docksweep savetest; do g++ -std=gnu++17 -DHOST -O2 -I../stubs -I$S $t.cpp $SRCS -o $t 2>&1 | grep -E "error" || true; done
rm -rf sdcard snaps; mkdir -p snaps
rm -rf sdcard; ./jobtest | tail -1; rm -rf sdcard; ./heretest; rm -rf sdcard; ./atlastest | tail -1; rm -rf sdcard; ./hubtest | tail -1; rm -rf sdcard; ./startest | tail -1; rm -rf sdcard; ./outposttest | tail -1; rm -rf sdcard; ./upgradetest | tail -1; rm -rf sdcard; ./turbtest | tail -1; rm -rf sdcard; ./servicetest | tail -1; rm -rf sdcard; ./shiptest | tail -1; rm -rf sdcard; ./specialtytest | tail -1; rm -rf sdcard; rm -rf sdcard; ./alientest | tail -1; rm -rf sdcard; ./docksweep
rm -rf d1 d2; mkdir -p d1 d2; (cd d1 && SM_DEVICE=1 timeout 120 ../duo > ../duo1.log 2>&1) & (cd d2 && SM_DEVICE=2 timeout 120 ../duo > ../duo2.log 2>&1) || true; wait
echo "signals, device 1: $(tail -1 duo1.log)"; echo "signals, device 2: $(tail -1 duo2.log)"
if ! tail -1 duo1.log | grep -q "ALL OK" || ! tail -1 duo2.log | grep -q "ALL OK"; then grep -h FAIL duo1.log duo2.log; echo "signals: FAILED"; exit 1; fi
rm -rf d1 d2 duo1.log duo2.log duo
rm -rf sdcard; ./savetest play | tail -1; echo "power cycle:"; ./savetest boot
rm -rf sdcard snaps jobtest heretest atlastest hubtest startest outposttest upgradetest turbtest servicetest shiptest specialtytest alientest docksweep savetest
