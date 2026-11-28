#!/bin/sh
# Build the live renderer (mpview) for Mantis Sprite Studio. Windows: run in the "MSYS2 MINGW64" shell
# (pacman -S --needed mingw-w64-x86_64-gcc); Linux/macOS: any g++. Run from tools/host.
set -e
cd "$(dirname "$0")"
S=../../../src/planet
SRCS="$(ls $S/*.cpp | grep -v main.cpp | tr '\n' ' ') $(ls ../../../src/core/*.cpp | tr '\n' ' ')"
OUT=mpview
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) OUT=mpview.exe; EXTRA="-static" ;; esac
g++ -std=gnu++17 -O2 -DHOST -I../stubs -I$S -I. mpview.cpp $SRCS $EXTRA -o $OUT
echo "built $OUT"
