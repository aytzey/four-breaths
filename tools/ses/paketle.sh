#!/usr/bin/env bash
# paketle.sh <wav folder> <ogg folder>    the last touch on every piece, and out as muzik_<name>.ogg
# A little warmth under 110 Hz, less of the box around 250, some air above, the sides drawn in so that a phone or one loudspeaker loses nothing.
set -eu
EQ="highpass=f=34,bass=g=2.5:f=105:w=.7,equalizer=f=250:t=q:w=.7:g=-3,treble=g=3:f=2600:w=.6,extrastereo=m=.78:c=0"
loud(){ ffmpeg -hide_banner -nostats -i "$1" -af "${2:-anull},ebur128" -f null - 2>&1 | awk '/^ *I:/{v=$2} END{print v}'; }
one(){ n=$(basename "$1" .wav); g=$(echo "$(loud "$1") - $(loud "$1" "$EQ")" | bc)
  ffmpeg -v error -y -i "$1" -af "$EQ,volume=${g}dB,alimiter=limit=.8:level=0:attack=8:release=120" -ar 48000 -c:a libvorbis -b:a 112k "$2/muzik_$n.ogg"; echo "$n ${g} dB  $(loud "$2/muzik_$n.ogg") LUFS  $(du -k "$2/muzik_$n.ogg" | cut -f1) KB"; }
export -f one loud; export EQ
mkdir -p "$2"; ls "$1"/*.wav | xargs -P 6 -I{} bash -c 'one {} "$0"' "$2"
