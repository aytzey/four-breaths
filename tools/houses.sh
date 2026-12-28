#!/usr/bin/env bash
# houses.sh <id>... | new   Buildings, from the raw model of the 3D queue to the game. 1. The raw model is drawn from above, front right and back left. 2. The painter goes over both (art/over.txt, for the old ones art/over_eski.txt), into art/raw/over; pictures that are there stay (delete them to paint again). 3. On ev3070 they are laid over the model (drape.py), it is finished (finish.py) and comes into art/mesh, with its picture for the build menu in assets/ui.
# build/ham/<id>.png shows it from all sides, build/ham/dr/<id>.png the paintings beside the model before and after.
# art/houses.txt knows how each is finished: d:key=val goes to drape.py, i:x,y,z (where its wheel sits) to icon.py, the rest to finish.py. new: every raw model that came since the last time.
set -eu; {   # read to its end before it runs: it may be changed meanwhile
cd "$(dirname "$(readlink -f "$0")")/.."; mkdir -p build/ham/dr build/over art/raw/over; R=sehir/yapi; touch build/ham/seen
have=$(ssh ev3070 'cd sehir/ham; stat -c "%n %Y" *.glb'); n=()
while read -r k _; do at=$(grep "^$k\.glb " <<< "$have") || continue
  if [ "$1" = new ]; then grep -qx "$at" build/ham/seen && continue; rm -f art/raw/over/"$k"_[ab].png; else [[ " $* " == *" $k "* ]] || continue; fi
  n+=("$k"); echo "$at" >> build/ham/seen; done < art/houses.txt
[ ${#n[@]} -gt 0 ] || { echo 'Nothing new.'; exit; }
ssh ev3070 "mkdir -p $R/{mesh,dr,view,over}"; rsync -a tools/{icon,drape,finish,repaint}.py ev3070:$R/
# finished paintings leave the laptop for ev3070:sehir/raw (rsync -a art/raw/ there before deleting); fetch them, or they would be painted anew
[ "$1" = new ] || printf '%s_a.png\n%s_b.png\n' $(printf '%s\n' "${n[@]}" | sed 'p') | rsync -a --ignore-existing --ignore-missing-args --files-from=- ev3070:sehir/raw/over/ art/raw/over/
todo=(); for k in "${n[@]}"; do [ -s "art/raw/over/${k}_a.png" ] && [ -s "art/raw/over/${k}_b.png" ] || todo+=("$k"); done
if [ ${#todo[@]} -gt 0 ]; then
  ssh ev3070 "cd $R; for k in ${todo[*]}; do nice ../v/bin/python drape.py ../ham/\$k.glb view view/\$k 2>&1 | grep -E 'rror' & done; wait"; printf '%s_a.png\n%s_b.png\n' $(printf '%s\n' "${todo[@]}" | sed 'p') | rsync -a --files-from=- ev3070:$R/view/ build/over/
  o=(); for k in "${todo[@]}"; do f=${k%%_*}; case $f in kor|akar|kaya|esin) ;; *) f=vale;; esac; t=art/over.txt; [[ $k != *_eski* ]] || t=art/over_eski.txt; for s in a b; do sed "s/@id/$k/g;s/@side/$s/g;s/@folk/$f/g" $t > "build/over/${k}_$s.txt"; o+=("build/over/${k}_$s.txt"); done; done
  OUT=over tools/paint.sh "${o[@]}"
fi
exec 6> build/ham/.lock; flock 6; ssh ev3070 "rm -rf $R/out; mkdir $R/out"   # one at a time from here on
printf '%s_a.png\n%s_b.png\n' $(printf '%s\n' "${n[@]}" | sed 'p') | rsync -a --files-from=- art/raw/over/ ev3070:$R/over/
for k in "${n[@]}"; do grep "^$k " art/houses.txt; done | ssh ev3070 "cat > $R/list.txt; cat > $R/one.sh <<'X'
set -- \$1; k=\$1; shift; d=(); f=(); at=; for x in \"\$@\"; do case \$x in d:*) d+=(\"\${x#d:}\");; i:*) at=@\${x#i:};; *) f+=(\"\$x\");; esac; done
nice ../v/bin/python drape.py ../ham/\$k.glb over/\${k}_a.png dr/\$k.glb dr/\$k.png ../resim/\$k.png \"\${d[@]}\" 2>&1 | tail -3
nice blender -b -t 3 -P finish.py -- dr/\$k.glb mesh/\$k.glb \"\${f[@]}\" 2>&1 | grep -E 'DONE|rror|line'
nice blender -b -t 3 -P icon.py -- sheet out mesh/\$k.glb 2>&1 | grep -E 'rror|line'
case \$k in *_kanat|*_eski*) ;; *) nice blender -b -t 3 -P icon.py -- icon out mesh/\$k.glb\$at 2>&1 | grep -E 'rror|line';; esac
X
cd $R; export CUDA_VISIBLE_DEVICES=; xargs -d '\n' -P 4 -n 1 bash one.sh < list.txt" || true
printf '%s.glb\n' "${n[@]}" | rsync -a --files-from=- ev3070:$R/mesh/ "${MESH:-art/mesh}/"; printf '%s.png\n' "${n[@]}" | rsync -a --files-from=- ev3070:$R/dr/ build/ham/dr/
rsync -a --include='yapi_*' --exclude='*' ev3070:$R/out/ "${UI:-assets/ui}/"; rsync -a --exclude='yapi_*' ev3070:$R/out/ build/ham/; exit; }
