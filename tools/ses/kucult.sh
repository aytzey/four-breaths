#!/usr/bin/env bash
# kucult.sh <wav folder> <ogg folder>    the sounds of sesler.py as they go into the game: places 80 kbit, everything else by quality
set -eu
one(){ n=$(basename "$1" .wav); [[ $n == yer_* ]] && q="-b:a 80k" || q="-q:a 5"; ffmpeg -nostdin -v error -y -i "$1" -c:a libvorbis $q "$2/$n.ogg"; }
export -f one
mkdir -p "$2"; ls "$1"/*.wav | xargs -P 6 -I{} bash -c 'one {} "$0"' "$2"
