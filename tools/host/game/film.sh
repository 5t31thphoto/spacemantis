#!/bin/sh
# The film: a trip down by hand and back up, every frame through the real firmware loop, into an MP4.
# usage: film.sh [ocean] [out.mp4]
cd "$(dirname "$0")"
R=../../../src
g++ -std=gnu++17 -O2 -w -DHOST -I../stubs -I$R -I$R/space film.cpp $R/main.cpp $R/core/*.cpp $R/planet/*.cpp $R/sea/*.cpp \
  $(ls $R/space/*.cpp | grep -v espnow) ../space/sig_transport_udp.cpp -o /tmp/film || exit 1
rm -rf film sdcard; /tmp/film ${1:-terra} || exit 1
python3 film_render.py || exit 1
ffmpeg -loglevel error -y -framerate 30 -i film/png/%04d.png -c:v libx264 -preset veryfast -crf 18 -pix_fmt yuv420p "${2:-film.mp4}"
