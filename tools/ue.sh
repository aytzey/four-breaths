#!/usr/bin/env bash
# ue.sh build                         sends this tree to its own folder on ev3070 (~/sehir/w/<name of the tree>) and compiles the editor's game
# ue.sh import                        build, then makes engine/Content (materials, models, pictures, sounds); only what changed
# ue.sh shot <tape.json> [W H]        plays a tape there without a window (docs/BANT.md) and brings pictures and times to build/shots/<tape>/
#                                     ends with something other than 0 when the tape did not come to its end; what an "expect" found wrong is in wrong.txt
# ue.sh pack                          build, import, and the finished game into dist/Linux here
# The picture is worked out by the processor, so that nobody waits for the graphics card (15 s and more; feature level SM5). GPU=1 uses the card, under its lock: only for measuring.
# SOUND=1 lets the tape sound, into a file instead of a loudspeaker: build/shots/<tape>/ses.ogg.
# FAST=1 leaves out the rsync'ed build before `shot`. Building and packing wait for the shared lock /tmp/ue-build.lock.
set -eu
[ -s "$(dirname "$(readlink -f "$0")")/../build/note.txt" ] && cat "$(dirname "$(readlink -f "$0")")/../build/note.txt" >&2 || true  # the manager's word to this worktree
cd "$(dirname "$(readlink -f "$0")")/.."
N=$(basename "$PWD"); [[ $PWD == */.wt/* ]] || N=main
H=${UE_HOST:-ev3070}; D=sehir/w/$N; what=${1:-build}
# What has changed under engine/ gets the time of its arrival, not that of the edit: Unreal takes an object for current that a build still running then has made later than the edit, but from the text before it.
send(){ ssh "$H" "mkdir -p $D/engine"; rsync -rlpc --delete --exclude=/{Binaries,Build,Content,DerivedDataCache,Intermediate,Saved} engine/ "$H:$D/engine/"; rsync -a --delete --exclude={.git,.wt,build,dist,art/raw,/engine} ./ "$H:$D/"; }
# For the same reason a tree sends nothing while its own last build is under way.
case $what in build|import|pack) [ "${UE_TREE:-}" = "$PWD" ] || { mkdir -p build; UE_TREE=$PWD exec flock -o build/.ue-tree.lock tools/ue.sh "$@"; } ;; esac
far(){ ssh "$H" "cd $D && UE=\$HOME/UnrealEngine P=\$PWD/engine/Nefes.uproject && $1"; }
LOCK='flock -o -w 3600 /tmp/ue-build.lock'
build(){ far "$LOCK \$UE/Engine/Build/BatchFiles/Linux/Build.sh NefesEditor Linux Development \$P -waitmutex" | grep -E 'error|Error|warning: unused|Result|undefined|conflict|^\* /' | grep -v 'Nefes.uproject' || true; far 'test -e engine/Binaries/Linux/libUnrealEditor-Nefes.so'; }
import(){ far "$LOCK \$UE/Engine/Binaries/Linux/UnrealEditor-Cmd \$P -run=pythonscript -script=\$PWD/engine/Tools/import.py -unattended -nullrhi -nosplash -stdout" | grep -E 'Nefes:|Error:|Traceback|assert|File "|Exception' | grep -vE 'LogAudioDevice|LogInit' | tee -a /dev/stderr | grep 'sounds are new' >/dev/null || { far "grep -aE 'Fatal|Assertion|^\\[.*Error:|\\[Callstack\\]|libUnrealEditor.*!' engine/Saved/Logs/Nefes.log | grep -av InternalLoad | tail -25 | cut -c1-230 | head -20" >&2 || true; echo "ue.sh: the import did not come to its end, nothing is packed" >&2; return 1; }; }
case $what in
build) send; build ;;
import) send; build; import ;;
shot) T=$(realpath "$2"); n=$(basename "$T" .json); [[ ${FAST:-} ]] || tools/ue.sh build
  ssh "$H" "rm -rf $D/engine/Saved/shots/$n; mkdir -p $D/engine/Saved/shots/$n"; scp -q "$T" "$H:$D/engine/Saved/shots/$n/tape.json"; scp -q tools/room.sh "$H:sehir/tools/.room"; ssh "$H" mv sehir/tools/.room sehir/tools/room.sh
  I=/usr/share/vulkan/icd.d/lvp_icd.json; V="VK_ICD_FILENAMES=$I VK_DRIVER_FILES=$I flock -o -w 1800 /tmp/sehir-shot.\$K nice"; [[ ${GPU:-} ]] && V="flock -o -w 3600 /tmp/gpu3070.lock"; V+=" \$HOME/sehir/tools/room.sh 10 choom -n 700 --"   # two editors at a time (-o: or the servers an editor leaves behind keep the lock), and they go before anything else when memory runs out
  Q=-nosound A=; [[ ${SOUND:-} ]] && Q= A="SDL_AUDIO_DRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE=\$S/ses.raw"
  code=0; far "K=\$((RANDOM % 2)); for i in 0 1; do flock -n /tmp/sehir-shot.\$i true && K=\$i; done; S=\$PWD/engine/Saved/shots/$n; env XDG_DATA_HOME=\$S/ev $A $V timeout -k 20 900 \$UE/Engine/Binaries/Linux/UnrealEditor \$P -game -RenderOffScreen -windowed -ResX=${3:-1280} -ResY=${4:-720} -ForceRes $Q -unattended -nosplash -stdout -AllowCPUDevices -NefesTape=\$S/tape.json > \$S/log.txt 2>&1; e=\$?; echo exit \$e; grep -E 'LogNefes|Fatal|Assertion|Ensure|Failed to compile Material|error:' \$S/log.txt | tail -30; [ ! -s \$S/ses.raw ] || { ffmpeg -nostdin -v error -y -f f32le -ar 48000 -ac 6 -i \$S/ses.raw -af 'pan=stereo|c0=c0+.7*c2+.7*c4|c1=c1+.7*c2+.7*c5' -c:a libvorbis -q:a 5 \$S/ses.ogg; rm \$S/ses.raw; }; exit \$e" || code=$?
  mkdir -p "build/shots/$n"; rsync -a --exclude=ev "$H:$D/engine/Saved/shots/$n/" "build/shots/$n/"; ls build/shots/"$n"
  [ $code = 0 ] || { echo "ue.sh: CUT OFF, the tape did not come to its end (exit $code; 124 and 137: longer than 15 minutes)" >&2; exit $code; } ;;
pack) send; build; import
  far "rm -rf dist; $LOCK timeout -k 20 1500 \$UE/Engine/Build/BatchFiles/RunUAT.sh BuildCookRun -project=\$P -platform=Linux -clientconfig=Shipping -build -cook -stage -pak -iostore -package -nodebuginfo -archive -archivedirectory=\$PWD/dist -unattended -nop4 -utf8output > pack.log 2>&1 || { grep -E 'rror' pack.log | head -20; exit 1; }
   find dist/Linux \( -name \"*.debug\" -o -name \"*.sym\" -o -name \"Manifest_*\" \) -delete; rsync -a --delete data/ dist/Linux/Nefes/data/; rsync -a --delete assets/ui/font dist/Linux/Nefes/; cp docs/CREDITS.md dist/Linux/ 2>/dev/null; UE=\$UE bash tools/notices.sh > dist/Linux/NOTICES.txt; du -sh dist/Linux"
  mkdir -p "/tmp/nefes-dist/$N"; [ -L dist ] || rm -rf dist; ln -sfn "/tmp/nefes-dist/$N" dist   # /home has no room for a game in every worktree
  rsync -a --delete "$H:$D/dist/Linux" dist/ ;;
*) sed -n '2,9p' "$0"; exit 1 ;;
esac
