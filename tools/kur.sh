#!/usr/bin/env bash
# kur.sh [folder]   Installs the finished game (tools/ue.sh pack) for this user: into ~/Games/FourBreaths, with an icon and an entry in the application menu.
# kur.sh back [folder]   Changes places with the version that was installed before; the same again brings the newer one back.
# The new version is laid beside the installed one and takes its place when it is complete: broken off halfway, the old one still plays, and running it again goes on from there.
# Valleys and settings lie elsewhere (~/.local/share/dort-nefes, ~/.config/Epic/Nefes) and are never touched.
set -eu
cd "$(dirname "$(readlink -f "$0")")/.."
Back=; [[ ${1:-} != back ]] || { Back=1; shift; }
From=dist/Linux; To=${1:-$HOME/Games/FourBreaths}; Share=${XDG_DATA_HOME:-$HOME/.local/share}; Bin=Nefes/Binaries/Linux/Nefes-Linux-Shipping
[[ $Back || -s $From/$Bin && -s $From/Nefes/Content/Paks/Nefes-Linux.ucas && -d $From/Nefes/data ]] || { echo "No finished game in $From yet. Make it with: tools/ue.sh pack"; exit 1; }
[[ ! -e $To || -e $To/$Bin || -z $(ls -A "$To") ]] || { echo "$To holds something else; choose another folder: tools/kur.sh <folder>"; exit 1; }
mkdir -p "$(dirname "$To")"; To=$(readlink -f "$To"); New=$To.new; Old=$To.before
for d in "$New" "$Old"; do [[ ! -e $d || -e $d/Nefes ]] || { echo "$d holds something else; move it away first. Nothing was changed."; exit 1; }; done
! pgrep -f "^$To/$Bin" >/dev/null || { echo 'Four Breaths is running. Close it first, then run this again.'; exit 1; }
if [[ $Back ]]; then
  [[ -e $To/four-breaths && -e $Old/four-breaths ]] || { echo "There have to be two versions, in $To and in $Old. Nothing was changed."; exit 1; }
  mv -T "$To" "$To.swap"; mv -T "$Old" "$To"; mv -T "$To.swap" "$Old"
  echo "The version from before is in $To again; the other one waits in $Old. The same command changes them back."; exit
fi
mb(){ if [[ -e $1 ]]; then du -sm "$1" | cut -f1; else echo 0; fi; }
need=$(( $(mb "$From/") - $(mb "$New") )); free=$(df --output=avail -BM "$(dirname "$To")" | tail -1 | tr -dc 0-9)
(( free - need >= 1536 )) || { echo "Not enough room: the game needs $need MB more, $free MB are free, and 1536 MB have to stay free. Nothing was changed."; exit 1; }
mkdir -p "$New/Nefes"; rsync -a --delete "$From/" "$New/"
rm -f "$New/Nefes.sh"
cat > "$New/four-breaths" <<'X'
#!/bin/sh
# Starts Four Breaths. That shaders are not compiled ahead, which kills Mesa on a Vega, is fixed in the game itself (engine/Source/Nefes/Nefes.cpp).
cd "$(dirname "$(readlink -f "$0")")" || exit 1
# Vulkan wakes the drivers of every maker, and that of Intel now and then falls over at the start. Where there is a card of AMD, only its own (RADV).
I=/usr/share/vulkan/icd.d/radeon_icd.json
[ -e $I ] && grep -qs 0x1002 /sys/class/drm/card*/device/vendor && export VK_DRIVER_FILES=$I VK_ICD_FILENAMES=$I
exec "$PWD/Nefes/Binaries/Linux/Nefes-Linux-Shipping" Nefes "$@"
X
chmod +x "$New/four-breaths" "$New/$Bin"
if [[ ! -e $To/four-breaths ]] || diff -rq -x four-breaths "$To" "$New" >/dev/null; then rm -rf "$To"; else rm -rf "$Old"; mv -T "$To" "$Old"; fi      # the same version again does not push out the one from before
mv -T "$New" "$To"
install -Dm644 assets/ui/birlik_dort.png "$Share/icons/hicolor/128x128/apps/four-breaths.png"
mkdir -p "$Share/applications"
cat > "$Share/applications/four-breaths.desktop" <<X
[Desktop Entry]
Type=Application
Name=Four Breaths
Comment=Get a stubborn little town through the winter with fire, water, earth and wind
Exec="$To/four-breaths"
Icon=four-breaths
Terminal=false
Categories=Game;Simulation;
StartupWMClass=Nefes-Linux-Shipping
X
update-desktop-database -q "$Share/applications" 2>/dev/null || true
gtk-update-icon-cache -qtf "$Share/icons/hicolor" 2>/dev/null || true
echo "Four Breaths is in $To ($(mb "$To") MB) and in the application menu.$([[ ! -e $Old ]] || echo " The version from before is in $Old; tools/kur.sh back brings it back.")"
