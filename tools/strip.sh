#!/usr/bin/env bash
# strip.sh <out.png> <people,with,commas> <moves,with,commas | all> [cell=170 frames=10 angle=35 folk=-2 old=0 high=13]   Film strips of the movements in data/moves.json, drawn here in a second by the code of the game.
# angle 0: from the side, 90: from the front. high: from how far above, in degrees (the player looks from about 40). "stand>wave": from one movement into the other. folk -2: the manner of the people in the name, -1: none, 0-3: Ember, Tide, Stone, Wind. The move "rest" is the model as it is, turning, coloured by what carries it; tools are a line. The people must be bound with "blender -b -P tools/bind.py -- <name> show=1".
# strip.sh check   Goes through all bodies and movements: feet that stand do not slide, nobody floats, no bone flies away, and nobody ever holds one straight arm out ahead and up while the other hangs (the Hitler salute), also not on the way from standing into a movement.
set -eu
[[ ${1:-} != check ]] || set -- - - check
cd "$(dirname "$(readlink -f "$0")")/.."; out=$1 who=$2 what=$3; shift 3; cell=170 frames=10 angle=35 folk=-2 old=0 high=13; for a in "$@"; do case $a in cell=*|frames=*|angle=*|folk=*|old=*|high=*) declare "$a";; *) echo "what is $a?"; exit 1;; esac; done
L=engine/Source/Nefes; mkdir -p build/bind; [[ -x build/bind/strip && -z $(find tools/strip.cpp $L/Life/NefesMoves.* -newer build/bind/strip) ]] || g++ -std=c++20 -O2 -Wall -Wextra -I$L tools/strip.cpp $L/Life/NefesMoves.cpp $L/Core/Json.cpp -o build/bind/strip
build/bind/strip . build/bind/strip.ppm "$cell" "$frames" "$angle" "$folk" "$old" "$who" "$what" "$high"; [[ $what != check ]] || exit 0; ffmpeg -v error -y -i build/bind/strip.ppm "$out"; rm build/bind/strip.ppm
