#!/usr/bin/env bash
# land.sh   Brings the branch of this worktree into main: rebase, core tests, build in Unreal, then main moves forward.
set -eu
[ -s "$(dirname "$(readlink -f "$0")")/../build/note.txt" ] && cat "$(dirname "$(readlink -f "$0")")/../build/note.txt" >&2 || true  # the manager's word to this worktree
cd "$(dirname "$(readlink -f "$0")")/.."
R=$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)"); B=$(git branch --show-current)
[[ $B != main ]] || { echo 'Run it in your own worktree.'; exit 1; }
[[ -z $(git status --porcelain) ]] || { echo 'Commit first:'; git status --short; exit 1; }
same(){ git diff --quiet "$1" "$2" -- engine data tools/test.sh; }
sure(){ now=$(git rev-parse main); git rebase "$now" || { echo 'Conflict: solve it, git rebase --continue, and land again.'; exit 1; }
  n=$(git diff --diff-filter=D --name-only main | wc -l); [[ $n -le 5 || -n ${DELETE:-} ]] || { echo "This would delete $n files from main (a stale index after a reset?):"; git diff --diff-filter=D --name-only main | head; echo 'Nothing landed. If it is meant: DELETE=1 tools/land.sh'; exit 1; }
  same "$now" HEAD || { [[ -n $on ]] && same "$on" "$now"; } || {   # nothing of the game is in it, or only pictures and words came in between: what was tested stays tested
    tools/test.sh
    git diff --quiet main -- engine/Source || { tools/ue.sh build | tee build/land.log; { grep -q 'Result: Succeeded' build/land.log && ! grep -qE 'error:|Result: Failed' build/land.log; } || { echo 'Does not build in Unreal; nothing landed.'; exit 1; }; }; }
  on=$now; }   # what was tested, not what main has become meanwhile
on=; mkdir -p build; sure   # the long part, while others land; under the lock only what has come since then
exec 8>"$R/.git/land.lock"; flock -w 5400 8; export FIRST=1
[[ $(git rev-parse main) = "$on" ]] || sure
git -C "$R" merge --ff-only -q "$B" && echo "landed: $(git log --oneline -1)"
