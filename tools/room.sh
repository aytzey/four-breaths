#!/bin/bash
# room.sh <GB> <command...>   On ev3070 (tools/ue.sh shot sends it): waits until so much memory is free, at most 25 minutes, then runs the command.
# An editor takes 7 to 8 GB, but only after half a minute; so the next one looks 45 s after the last has begun. Four editors died of this on 27 Dec.
exec 9> /tmp/sehir-room.lock; flock -w 1500 9
for i in $(seq 300); do [ "$(awk '/MemAvailable/{print int($2/1048576)}' /proc/meminfo)" -ge "$1" ] && break; sleep 5; done
sleep 45 > /dev/null 2>&1 < /dev/null &
exec 9>&-; shift
# An editor sometimes locks up while it starts: every thread waits and no line comes any more (three times in the night of 28 Dec, with memory and disk free).
# So one that for two minutes writes nothing and does nothing is ended and started again, three times in all. One that draws is busy even when it is silent.
trap '[ -z "${p:-}" ] || kill "$p"; exit 143' TERM INT HUP
for try in 1 2 3; do
  "$@" & p=$!; still=0 size=-1 work=0 locked=
  while sleep 5; kill -0 $p 2>/dev/null; do
    s=$(stat -Lc %s /proc/$$/fd/1) w=$(cat /proc/$p/stat $(pgrep -P $p | sed 's|.*|/proc/&/stat|') 2>/dev/null | awk '{n += $14 + $15} END {print n + 0}')
    if [ "$s" != "$size" ] || [ $((w - work)) -gt $((${STILL:-120} * 5)) ]; then size=$s work=$w still=0; else still=$((still + 5)); fi
    [ $still -lt "${STILL:-120}" ] || { locked=1; echo "room.sh: locked up, ended (try $try)"; kill $p; break; }
  done
  wait $p; e=$?
  [ -n "$locked" ] || exit $e
done
exit 75
