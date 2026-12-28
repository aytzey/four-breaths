#!/usr/bin/env bash
# solid.sh add <name>[:faces[:texture[:seed[:size[:fill]]]]] ...   art/raw/<name>.png joins the queue on ev3070 that makes 3D models, one after another (about 50 s each).
#                                                    defaults 12000 faces, texture 1024, seed 42, size 512, fill 8: right for buildings (rooms behind windows are solid, verandas stay open);
#                                                    fill 20 for airy things (parasol roofs, leaves), 3 for closed bodies, 1 for terraces whose smooth walls still tear. Size 1024 takes five times as long: only for what comes out bad. Adding again makes it anew.
# solid.sh list                                      what waits, what is done, what failed
# solid.sh get <name> ...                            finished raw models to build/ham/
# solid.sh look <name> ...                           renders raw models from four sides into build/ham/<name>.png
set -eu
[ -s "$(dirname "$(readlink -f "$0")")/../build/note.txt" ] && cat "$(dirname "$(readlink -f "$0")")/../build/note.txt" >&2 || true  # the manager's word to this worktree
cd "$(dirname "$(readlink -f "$0")")/.."; H=ev3070; what=${1:-}; shift || true
case $what in
add) ssh $H 'mkdir -p sehir/{resim,ham,tools}'; scp -q tools/solid.py $H:sehir/tools/; scp -q tools/solid-queue.sh $H:sehir/tools/.new; ssh $H "mv sehir/tools/.new sehir/tools/solid-queue.sh"   # a running queue goes on reading the old file
  for a in "$@"; do IFS=: read -r n f t s b l <<<"$a"; scp -q "art/raw/$n.png" "$H:sehir/resim/$n.png"; ssh $H "cd sehir; rm -f ham/$n.glb resim/$n.bad; echo ${f:-12000} ${t:-1024} ${s:-42} ${b:-512} ${l:-8} > resim/$n.arg"; done
  ssh $H 'cd sehir; setsid nohup bash tools/solid-queue.sh > /dev/null 2>&1 < /dev/null &' ;;
list) ssh $H 'cd sehir; for p in $(ls -tr resim/*.png); do n=$(basename $p .png); [ -e ham/$n.glb ] && echo "done    $n" || { [ -e resim/$n.bad ] && echo "failed  $n: $(tail -c 200 resim/$n.bad)" || echo "waits   $n"; }; done; tail -2 ham/log.txt 2>/dev/null' ;;
get) mkdir -p build/ham; for n in "$@"; do scp -q "$H:sehir/ham/$n.glb" build/ham/; done ;;
look) mkdir -p build/ham; for n in "$@"; do [ -s "build/ham/$n.glb" ] || scp -q "$H:sehir/ham/$n.glb" build/ham/; blender -b -P tools/look.py -- "build/ham/$n.glb" "build/ham/$n.png" 2>&1 | grep -E 'SIZE|Error'; done ;;
*) sed -n '2,8p' "$0"; exit 1 ;;
esac
