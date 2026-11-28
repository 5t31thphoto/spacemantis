#!/bin/sh
# A ~70 s listening tour through the real firmware's sound -> snaps/tour.wav and snaps/tour.mp3 (needs ffmpeg).
set -e
cd "$(dirname "$0")"
S=../../../src/sea
SRCS="$(ls $S/*.cpp | grep -v main.cpp | tr '\n' ' ') $(ls ../../../src/core/*.cpp | tr '\n' ' ')"
g++ -std=gnu++17 -O2 -fno-math-errno -DHOST -w -I../stubs -I$S -I. listen.cpp $SRCS -o listen
mkdir -p snaps
./listen
ffmpeg -loglevel error -y -i snaps/tour.wav -codec:a libmp3lame -b:a 160k snaps/tour.mp3 && echo "snaps/tour.mp3"
rm -f listen
