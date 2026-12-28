#!/usr/bin/env bash
# test.sh [name...]   Builds the core with g++ and runs Core/Tests/*.cpp (all, or those named). Each test is a program that gets the data folder and answers 0 when all is well; only one that went wrong is kept (30 MB each, in every worktree).
set -eu
cd "$(dirname "$(readlink -f "$0")")/.."
C=engine/Source/Nefes/Core; B=/tmp/nefes-core${PWD//\//_}; mkdir -p "$B"   # not in the worktree: /home is nearly full
F="-std=c++20 -O1 -g1 -gz -Wall -Wextra -Werror=shadow -Wno-missing-field-initializers -fno-exceptions -fno-rtti -fsanitize=address,undefined -D_GLIBCXX_ASSERTIONS -DNEFES_TESTS -I$C"
seat(){ while :; do for k in 1 2; do exec 9>"/tmp/nefes-test.$k"; flock -n 9 && return; done; sleep 2; done; }; [[ ${FIRST:-} ]] || seat   # two runs at a time on the laptop, six workers share it; whoever holds the lock of land.sh waits for no seat, all others wait for him
want=("$C"/*.cpp); for f in "$C"/Tests/*.cpp; do [[ $# -eq 0 || " $* " == *" $(basename "$f" .cpp) "* ]] && want+=("$f"); done
N=2; [[ ${FIRST:-} ]] && N=0   # the one all others wait for goes before them
export CCACHE_DIR=/tmp/nefes-cache CCACHE_MAXSIZE=800M CCACHE_NOHASHDIR=1   # what one worktree has compiled the others take over
jobs=(); for f in "${want[@]}"; do o=$B/$(basename "$f" .cpp).o; [[ -e $o && -z $(find "$f" "$C"/*.h -newer "$o" -print -quit) ]] || jobs+=("$f" "$o"); done
[[ ${#jobs[@]} -eq 0 ]] || printf '%s\n' "${jobs[@]}" | xargs -P 3 -n 2 nice -n $N bash -c 'ccache g++ '"$F"' -c "$0" -o "$1"'
core=(); for f in "$C"/*.cpp; do core+=("$B/$(basename "$f" .cpp).o"); done
run=(); for f in "$C"/Tests/*.cpp; do n=$(basename "$f" .cpp); [[ $# -eq 0 || " $* " == *" $n "* ]] && run+=("$(cat "$B/$n.s" 2>/dev/null || echo 999) $n"); done; bad=0   # the longest first, by how many seconds they took last time
[[ ${#run[@]} -eq 0 ]] || printf '%s\n' "${run[@]}" | sort -rn | cut -d' ' -f2 | CORE="${core[*]}" B=$B xargs -P 4 -I{} nice -n $N bash -c 'g++ -gz -fsanitize=address,undefined "$B/{}.o" $CORE -o "$B/{}" && SECONDS=0 && "$B/{}" data > "$B/{}.txt" 2>&1; e=$?; echo $SECONDS > "$B/{}.s"; cat "$B/{}.txt"; [ $e = 0 ] && rm "$B/{}" && echo "ok    {}  $SECONDS s" || { echo "WRONG {}"; exit 1; }' || bad=1
twice=$(find engine/Source -name '*.cpp' -printf '%f\n' | sort -f | uniq -Di); [[ -z $twice ]] || { echo "WRONG Unreal refuses two .cpp of the same name, also when only the case differs: "$twice; bad=1; }
! grep -rnP --exclude-dir=Tests --exclude-dir=tr '[çğıöşüÇĞİÖŞÜ]' data engine/Source engine/Config || { echo "WRONG Turkish in the lines above; the game is English (docs/ENGLISH.md)"; bad=1; }
python3 tools/tr.py || { echo "WRONG data/tr, see the head of tools/tr.py"; bad=1; }
# What the test players do a person at the screen must be able to do, too: every verb of Town they use is called in UI or Game. The tape is no person.
for v in $(grep -oP '^\tstd::string \K\w+(?=\([^;]*\);)' "$C/Town.h" | sort -u); do
  ! grep -qP "\bt\.$v\(" "$C/Tests/winter.cpp" || grep -rqP --include='*.cpp' --exclude=NefesTape.cpp "\bTown\.$v\(" engine/Source/Nefes/UI engine/Source/Nefes/Game || { echo "WRONG nobody at the screen can call Town::$v, but the players of Tests/winter.cpp do"; bad=1; }
done
exit $bad
