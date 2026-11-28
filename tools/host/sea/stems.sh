#!/bin/sh
# Every sound on its own -> snaps/stems/*.wav and *.mp3 (needs ffmpeg for the MP3s).
set -e
cd "$(dirname "$0")"
S=../../../src/sea
SRCS="$(ls $S/*.cpp | grep -v main.cpp | tr '\n' ' ') $(ls ../../../src/core/*.cpp | tr '\n' ' ')"
g++ -std=gnu++17 -O2 -fno-math-errno -DHOST -w -I../stubs -I$S -I. stems.cpp $SRCS -o stems
rm -rf snaps/stems; mkdir -p snaps/stems
./stems
cp stems_index.md snaps/stems/INDEX.md
for f in snaps/stems/*.wav; do ffmpeg -loglevel error -y -i "$f" -codec:a libmp3lame -b:a 160k "${f%.wav}.mp3"; done
cp stems_index.md snaps/stems/INDEX.md
rm -f stems
