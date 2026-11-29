#!/bin/sh
# The footprint, world by world, and a leak guard: many trips, and the heap must come back to where it was.
cd "$(dirname "$0")"
R=../../../src
g++ -std=gnu++17 -O2 -w -DHOST -I../stubs -I$R -I$R/space memprobe.cpp $R/main.cpp $R/core/*.cpp $R/planet/*.cpp $R/sea/*.cpp \
  $(ls $R/space/*.cpp | grep -v espnow) ../space/sig_transport_udp.cpp -o /tmp/memprobe || exit 1
rm -rf sdcard; /tmp/memprobe
