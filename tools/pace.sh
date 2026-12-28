#!/usr/bin/env bash
# pace.sh [hours=10] [first seed=1] [last seed=8]   The game at the pace of a hand: what three characters meet, hour by hour (Core/Tests/pace.cpp; how to read it: docs/ZANAAT.md, "Pace"). A minute or two.
# Why somebody is stuck: build/pace/pace data crafts 14 3 3 log
set -eu
cd "$(dirname "$(readlink -f "$0")")/.."
C=engine/Source/Nefes/Core; B=build/pace; mkdir -p "$B"
F="-std=c++20 -O2 -fno-exceptions -fno-rtti -DNEFES_TESTS -I$C"
for f in "$C"/*.cpp "$C"/Tests/pace.cpp; do o=$B/$(basename "$f" .cpp).o; [[ -e $o && -z $(find "$f" "$C"/*.h "$C"/Tests/townlife.cpp -newer "$o" -print -quit) ]] || echo "$f $o"; done | xargs -r -P 3 -L 1 nice bash -c 'g++ '"$F"' -c "$0" -o "$1"'
g++ "$B"/*.o -o "$B/pace"
for k in hurries builds crafts; do nice "$B/pace" data $k "${1:-10}" "${2:-1}" "${3:-8}" > "$B/$k.txt" & done; wait
cat "$B"/{hurries,builds,crafts}.txt
