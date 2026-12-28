#!/usr/bin/env bash
# living.sh queue|look|done <id>...   Plants, people, animals and boats: art/canlar.txt knows faces and size of each. queue: its picture to the 3D queue; look: the raw models in one picture; done: on ev3070 the picture is laid over the raw model (drape.py; drape=no leaves it out, drape=a=1,b=2 are its arguments); raw=<name>: the raw model has another name, the model is thinned and finished, and comes into art/mesh (or $TO).
set -eu
cd "$(dirname "$(readlink -f "$0")")/.."; what=$1; shift; R=sehir/canlar
case $what in
queue) for n in "$@"; do read -r _ _ rest < <(grep "^$n " art/canlar.txt); fill=3; [[ $n != doga_* || $rest == *stone=1* ]] || fill=20; tools/solid.sh add "$n:9000:1024:${SEED:-42}:512:$fill"; done ;;   # the 3D machine folds triangles over each other when it has to make few: finish.py thins them out
look) for n in "$@"; do rm -f "build/ham/$n.glb"; tools/solid.sh look "$n"; done
  python3 - "$@" <<'P'
import sys; from PIL import Image
s = Image.new("RGB", (1920, 480 * len(sys.argv[1:])), "#b8b4ac")
for k, n in enumerate(sys.argv[1:]): i = Image.open(f"build/ham/{n}.png").convert("RGBA"); s.paste(i, (0, 480 * k), i)
s.save("build/look.jpg", quality=88)
P
  ;;
done) ssh ev3070 "mkdir -p $R/{tools,art/raw,art/mesh,ham}"; rsync -a tools/{finish,repaint,drape}.py ev3070:$R/tools/; printf '%s.png\n' "$@" | rsync -a --files-from=- art/raw/ ev3070:$R/art/raw/
  for n in "$@"; do grep "^$n " art/canlar.txt; done | ssh ev3070 "cat > $R/list.txt; cat > $R/one.sh <<'X'
read -r n faces rest <<<\"\$1\"; d=\$(grep -oP 'drape=\\K\\S*' <<<\"\$rest\"); raw=\$(grep -oP 'raw=\\K\\S*' <<<\"\$rest\"); raw=\$HOME/sehir/ham/\${raw:-\$n}.glb; rest=\$(sed -E 's/(drape|raw)=\\S*//g' <<<\"\$rest\")
case \"\$rest \" in *lamp=0\ *) [ \"\$d\" = no ] || d=\$d,bright=9;; esac   # yellow cloth is no lamp
if [ \"\$d\" = no ]; then cp \$raw ham/\$n.glb; else nice \$HOME/sehir/v/bin/python tools/drape.py \$raw art/raw/\$n.png ham/\$n.glb ham/\$n.png \${d//,/ } 2>&1 | grep -E 'DRAPED|Error'; fi
nice blender -b -t 3 -P tools/finish.py -- ham/\$n.glb art/mesh/\$n.glb tex=512 faces=\$faces \$rest 2>&1 | grep -E 'DONE|FACE|LEAVES|Error'
X
cd $R; xargs -d '\n' -P 5 -n 1 bash one.sh < list.txt"
  mkdir -p "${TO:-art/mesh}"; printf '%s.glb\n' "$@" | rsync -a --files-from=- ev3070:$R/art/mesh/ "${TO:-art/mesh}/" ;;
esac
