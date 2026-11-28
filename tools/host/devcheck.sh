#!/bin/sh
# The device path, syntax only: every source compiled with HOST undefined (as on the ESP32) against the stubs
# and the stand-ins in devstubs/ for the ESP-IDF headers. Catches mistakes in code only the device runs.
cd "$(dirname "$0")"
R=../../src
fail=0
for f in $R/core/*.cpp $R/main.cpp $R/planet/*.cpp $R/sea/*.cpp $R/space/*.cpp; do
  out=$(g++ -std=gnu++17 -fsyntax-only -w -Istubs -Idevstubs -include stubs/Arduino.h -I$(dirname $f) $f 2>&1 | grep -E "error" | head -5)
  if [ -n "$out" ]; then echo "$f:"; echo "$out"; fail=1; fi
done
[ $fail = 0 ] && echo "device path: every source compiles (syntax)"
exit $fail
