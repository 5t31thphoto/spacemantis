#!/bin/sh
# The whole game: all three worlds linked together through the director (src/main.cpp).
cd "$(dirname "$0")"
R=../../../src
g++ -std=gnu++17 -O2 -w -DHOST -I../stubs -I$R -I$R/space game.cpp $R/main.cpp $R/core/*.cpp $R/planet/*.cpp $R/sea/*.cpp \
  $(ls $R/space/*.cpp | grep -v espnow) ../space/sig_transport_udp.cpp -o /tmp/game || exit 1
rm -rf sdcard snaps; /tmp/game || exit 1
