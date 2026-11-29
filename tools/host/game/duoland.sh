#!/bin/sh
# Two pilots land from one shared sky (signals): two copies of the whole game over localhost UDP.
cd "$(dirname "$0")"
R=../../../src
g++ -std=gnu++17 -O2 -w -DHOST -I../stubs -I$R -I$R/space duoland.cpp $R/main.cpp $R/core/*.cpp $R/planet/*.cpp $R/sea/*.cpp \
  $(ls $R/space/*.cpp | grep -v espnow) ../space/sig_transport_udp.cpp -o /tmp/duoland || exit 1
ok=1
for W in terra ocean; do
  rm -rf d1 d2; mkdir -p d1 d2
  (cd d1 && SM_MEET_WORLD=$W SM_DEVICE=1 timeout 900 /tmp/duoland > ../duoland1.log 2>&1) & (cd d2 && SM_MEET_WORLD=$W SM_DEVICE=2 timeout 900 /tmp/duoland > ../duoland2.log 2>&1); wait
  echo "==== $W"
  cat duoland1.log duoland2.log | grep -v "^\s*$"
  w1=$(grep WORLD duoland1.log | cut -d' ' -f3-); w2=$(grep WORLD duoland2.log | cut -d' ' -f3-)
  if [ -n "$w1" ] && [ "$w1" = "$w2" ]; then echo "ok   both devices have the same world: $w1"; else echo "FAIL the worlds differ: '$w1' vs '$w2'"; ok=0; fi
  case "$w1" in *$W*) ;; *) echo "FAIL expected a $W world"; ok=0;; esac
  tail -1 duoland1.log | grep -q "ALL OK" && tail -1 duoland2.log | grep -q "ALL OK" || ok=0
  cp duoland1.log duoland1_$W.log; cp duoland2.log duoland2_$W.log
done
rm -rf d1 d2
[ $ok = 1 ] && echo "duoland: ALL OK"
