#!/bin/bash
# On ev3070: makes a model of every picture that has none, oldest first, and ends when nothing is left. Only one runs.
# It keeps the card for about five minutes at a time: loading the networks anew for every single model costs more than the model. Then whoever waits gets it.
# The server (ComfyUI, port 8199) belongs to whoever has the card: it is started for that time only, when 15 GB of memory are free, and is the first to go when memory runs out (the other project does the same, ~/ucboyut/betik/sira6.sh).
cd ~/sehir; exec 7> resim/.lock; flock -n 7 || exit 0
next(){ n=""; for a in $(ls -tr resim/*.arg 2>/dev/null); do k=$(basename "$a" .arg); [ -e "ham/$k.glb" ] || [ -e "resim/$k.bad" ] || { n=$k; break; }; done; [ -n "$n" ]; }
up(){ curl -sf -m 9 -o /dev/null http://127.0.0.1:8199/system_stats; }
room(){ [ "$(awk '/MemAvailable/{print int($2/1048576)}' /proc/meminfo)" -ge 15 ]; }
srv=""; trap '[ -z "$srv" ] || kill $srv' EXIT
while next; do
  exec 8> /tmp/gpu3070.lock; flock -w 7200 8 7>&- || exit 1; SECONDS=0   # stand in line first: while the neighbour has the card there are never 15 GB free
  for i in $(seq 15); do room && break; sleep 2; done
  if room; then
    up || { (cd ~/ucboyut/ComfyUI && exec choom -n 900 -- nice ../v/bin/python main.py --listen 127.0.0.1 --port 8199 --disable-metadata --preview-method none --cache-none --disable-pinned-memory --fast-disk --disable-api-nodes > ~/sehir/ham/server.log 2>&1 < /dev/null 7>&- 8>&-) & srv=$!; }
    for i in $(seq 60); do up && break; sleep 1; done
    while [ $SECONDS -lt 300 ] && next && up; do
      read -r f t s b < "resim/$n.arg"
      BOY=$b timeout 1200 python3 tools/solid.py "$n" "$f" "$t" "$s" >> ham/log.txt 2> "resim/$n.err" 7>&- 8>&- || ! up || mv "resim/$n.err" "resim/$n.bad"   # a server that died is no fault of the picture
      rm -f "resim/$n.err"
    done
    [ -z "$srv" ] || { kill $srv; wait $srv 2>/dev/null; srv=""; }
  fi
  exec 8>&-; sleep 25   # the neighbour looks for free memory every 20 s only: this lets it in between two turns of ours
done
