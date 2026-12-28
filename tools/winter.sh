#!/usr/bin/env bash
# winter.sh [seeds=20]   Is the first winter fair? Four players (Core/Tests/winter.cpp) live through it on so many seeds; prints the table of docs/SURVIVAL.md, "It is done when". Answers 0 when all of it holds.
# winter.sh <idle|careless|careful|newcomer> <hardness 0-2> <seed>   One year day by day, with every death and its reasons.
set -eu
cd "$(dirname "$(readlink -f "$0")")/.."
C=engine/Source/Nefes/Core; B=/tmp/nefes-winter${PWD//\//_}; mkdir -p "$B"
export CCACHE_DIR=/tmp/nefes-cache CCACHE_MAXSIZE=800M CCACHE_NOHASHDIR=1
F="-std=c++20 -O2 -fno-exceptions -fno-rtti -DNEFES_TESTS -I$C"
for f in "$C"/*.cpp "$C"/Tests/winter.cpp; do o=$B/$(basename "$f" .cpp).o; [[ -e $o && -z $(find "$f" "$C"/*.h "$C"/Tests/Test.h -newer "$o" -print -quit) ]] || echo "$f $o"; done | xargs -r -P 4 -L 1 nice bash -c 'ccache g++ '"$F"' -c "$0" -o "$1"'
g++ "$B"/*.o -o "$B/winter"
if [ $# -ge 3 ]; then exec "$B/winter" data "$1" "$2" "$3" "$3" log; fi
rm -f "$B"/*.txt
export DAYS="${DAYS:-24}"      # to the thaw: on day 20 the year is over and the cold is not
for s in $(seq "${1:-20}"); do for r in "idle 1" "careless 1" "careful 1" "careful 0" "newcomer 1"; do echo "$r $s"; done; done | xargs -P 6 -L 1 nice bash -c '"$0/winter" data $1 $2 $3 $3 > "$0/$1-$2-$3.txt" || echo "seed=$3 broke=1" > "$0/$1-$2-$3.txt"' "$B"
python3 - "$B" <<'P'
import collections, glob, re, sys
rows = [("idle", 1, "Idle"), ("careless", 1, "Careless"), ("careful", 1, "Careful"), ("careful", 0, "Careful, Gentle"), ("newcomer", 1, "Newcomer")]
bad = 0; elements = collections.Counter(); dead = told = 0; mean = worst = 0
def years(k, h):
    out = []
    for f in glob.glob(f"{sys.argv[1]}/{k}-{h}-*.txt"):
        for l in open(f):
            if l.startswith("seed="): out.append(collections.defaultdict(float, {a: float(b) for a, b in re.findall(r"(\S+?)=([-\d.]+)", l)}))
    return out
def say(ok, text):
    global bad; bad += not ok; print(("ok     " if ok else "NOT YET ") + text)
print(f"{'':16}{'alive':>14}{'dead':>6}{'left':>6}{'came':>6} | {'food':>5}{'wood':>6} day 15 | {'food':>5}{'wood':>6} at the end | trust   died of")
all_ = {}
for k, h, name in rows:
    y = all_[name] = years(k, h); n = max(1, len(y)); m = lambda x: sum(q[x] for q in y) / n
    a = sorted(q["alive"] for q in y); by = collections.Counter()
    for q in y:
        for x in q: by[x[3:]] += q[x] if x.startswith("by:") else 0
        for e in ("fire", "water", "earth", "wind"): elements[e] += q[e]
        dead += q["dead"]; told += q["told"]; mean = max(mean, q["mean"]); worst = max(worst, q["worst"])
    print(f"{name:16}{m('alive'):5.1f} ({a[0]:.0f}-{a[-1]:.0f}){'':2}{m('dead'):6.1f}{m('left'):6.1f}{m('came'):6.1f} | {m('food15'):5.1f}{m('wood15'):6.0f}        | {m('food'):5.1f}{m('wood'):6.0f}            | {m('trust'):5.0f}   " + ", ".join(f"{x} {c/n:.1f}" for x, c in by.most_common(4) if c))
N = len(all_["Idle"]); part = lambda x: -(-N * x // 20)          # of 20
broke = sum(q["broke"] for y in all_.values() for q in y); say(not broke, f"{broke:.0f} years broke off")
c = sum(q["alive"] < 6 for q in all_["Idle"]); say(c >= part(18), f"Idle loses the town (fewer than six are left) on {c} of {N}, wanted {part(18)}")
c = sum(4 <= q["dead"] + q["left"] <= 14 for q in all_["Careless"]); say(c >= part(14), f"Careless loses 4 to 14 on {c} of {N}, wanted {part(14)}")
c = sum(q["dead"] + q["left"] <= 2 for q in all_["Careful"]); say(c >= part(18), f"Careful loses at most 2 on {c} of {N}, wanted {part(18)}")
c = sum(q["dead"] + q["left"] == 0 for q in all_["Careful, Gentle"]); say(c == N, f"Careful on Gentle loses nobody on {c} of {N}, wanted {N}")
c = sum(q["alive"] >= 20 for q in all_["Newcomer"]); say(c >= part(16), f"Newcomer, who does only what the advice line says, keeps 20 or more on {c} of {N}, wanted {part(16)}")
un = collections.Counter({x[3:]: 0 for y in all_.values() for q in y for x in q if x.startswith("un:")})
for y in all_.values():
    for q in y:
        for x in q: un[x[3:]] += q[x] if x.startswith("un:") else 0
say(told == dead, f"{told:.0f} of {dead:.0f} deaths have two causes and one in the player's hands" + ("; missing at " + ", ".join(f"{x} {c:.0f}" for x, c in un.most_common(4) if c) if told < dead else ""))
s = max(1, sum(elements.values())); say(all(.1 <= elements[e] / s <= .5 for e in ("fire", "water", "earth", "wind")), "of all troubles " + ", ".join(f"{e} {elements[e]/s:.0%}" for e in ("fire", "water", "earth", "wind")) + "; each 10 to 50% wanted")
print(f"       a game minute takes {mean:.3f} ms on average in the slowest year, {worst:.1f} ms at worst (with six at a time on this machine)")
sys.exit(bad > 0)
P
