#!/usr/bin/env bash
# paint.sh [-j N] <order.txt...>   Paints art/raw/<name>.png from each order with Codex's image tool (about 80 s each, remote).
# OUT=folder: into a folder of art/raw. An order's first line is "refs: <png> <png>" (paths from art/, may be empty); the rest is the brief. Finished pictures are skipped: delete the png to paint again.
set -u
[ -s "$(dirname "$(readlink -f "$0")")/../build/note.txt" ] && cat "$(dirname "$(readlink -f "$0")")/../build/note.txt" >&2 || true  # the manager's word to this worktree
R=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd); J=4; [ "${1:-}" = -j ] && { J=$2; shift 2; }
# Only the picture tool is wanted: the MCP servers of the user's Codex would take half a gigabyte each time. At most four pictures at once on the whole laptop.
quiet(){ sed -nE 's/^\[mcp_servers\.([A-Za-z0-9_-]+)\]$/\1/p' ~/.codex/config.toml | while read -r m; do printf '%s\n' -c "mcp_servers.$m.enabled=false"; done; }
seat(){ while :; do for k in 1 2 3 4; do exec 5>"/tmp/nefes-paint.$k"; flock -n 5 && return; done; sleep 2; done; }
one(){ seat; mapfile -t Q < <(quiet); t=$(realpath "$1"); n=$(basename "$t" .txt); o=$R/art/raw/${OUT:-.}/$n.png; mkdir -p "$(dirname "$o")"; [ -s "$o" ] && { echo "there: $n"; return; }
  read -r _ refs < "$t"; r=(); for f in $refs; do r+=(-i "$R/art/$f"); done
  for try in 1 2; do w=$(mktemp -d)
    { echo 'Call the built-in image_gen tool exactly once with the brief below. Write no code and no other files. Then copy the resulting PNG unchanged to ./out.png and answer with its pixel size only.'; echo; tail -n +2 "$t"; } |
      (cd "$w" && nice timeout 900 codex exec --skip-git-repo-check --ephemeral --no-read-memories --no-subagents -c model_reasoning_effort='"low"' "${Q[@]}" "${r[@]}" - >log.txt 2>&1)
    [ -s "$w/out.png" ] && { mv "$w/out.png" "$o"; rm -rf "$w"; echo "ok: $n"; return; }
    tail -c 300 "$w/log.txt"; rm -rf "$w"; done; echo "FAILED: $n"; }
export -f one seat quiet; export R; printf '%s\n' "$@" | xargs -P "$J" -I{} bash -c 'one {}'
