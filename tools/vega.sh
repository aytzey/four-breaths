#!/usr/bin/env bash
# vega.sh <tape.json> [W H]   Plays a tape in the packed game (tools/ue.sh pack) on this laptop's own graphics, without a window; pictures and times to build/vega/<tape>/. This is where speed counts.
# LONG=600 lets it play for so many seconds instead of 170 (tools/enduring.py makes a tape for that).
# FRESH=1 starts with an empty store of shaders, as on the first start at the player's.
# Only the driver for AMD is woken: that for Intel now and then falls over at the start (tools/kur.sh does the same for the player).
# Ends with 1 when the tape found something wrong (wrong.txt: an "expect" that did not hold, an unknown step), otherwise with what the game ended with (124: it did not come to its end in time).
# (A home of its own, so that a tape never touches the saves and settings of the player.)
set -eu
cd "$(dirname "$(readlink -f "$0")")/.."
T=$(realpath "$1"); n=$(basename "$T" .json); D=$PWD/build/vega/$n; rm -rf "$D"; mkdir -p "$D"; cp "$T" "$D/tape.json"
C=$HOME/.cache; [[ ! ${FRESH:-} ]] || { C=$D/fresh; mkdir -p "$C"; }
exec 6>/tmp/nefes-vega.lock; flock -w 900 6
VK_DRIVER_FILES=/usr/share/vulkan/icd.d/radeon_icd.json XDG_CACHE_HOME=$C HOME=$D/ev XDG_DATA_HOME=$D/ev timeout "${LONG:-170}" dist/Linux/Nefes/Binaries/Linux/Nefes-Linux-Shipping Nefes -NefesTape="$D/tape.json" -RenderOffScreen -windowed -ResX="${2:-1920}" -ResY="${3:-1080}" -ForceRes -nosound -unattended > "$D/log.txt" 2>&1 && code=0 || { code=$?; echo "exit $code"; }
[ ! -e "$D/times.txt" ] || cat "$D/times.txt"; ls "$D"
[ ! -e "$D/wrong.txt" ] || { cat "$D/wrong.txt"; code=1; }
exit $code
