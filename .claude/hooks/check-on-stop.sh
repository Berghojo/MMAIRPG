#!/usr/bin/env bash
# Claude Code "Stop" hook: before Claude ends a turn, run tools/check.sh if C++/CMake sources
# differ from HEAD (--static: never uses the GPU). On failure, exit 2 so Claude sees the errors and keeps working.
#
# Loop protection without giving up early: the hook fingerprints the working tree. It only
# blocks again if the tree changed since the last time it blocked - so every retry has to be
# an actual fix attempt, and if Claude stops without changing anything it is allowed to stop
# (and should then report the red state to the user).
set -uo pipefail
cd "${CLAUDE_PROJECT_DIR:-$(git rev-parse --show-toplevel 2>/dev/null || pwd)}" || exit 0
cat >/dev/null  # hook input (JSON) is not needed

[ "${MM_SKIP_STOP_CHECK:-0}" = 1 ] && exit 0
git rev-parse --git-dir >/dev/null 2>&1 || exit 0

PATHS=(':(glob)**/*.cpp' ':(glob)**/*.hpp' ':(glob)**/CMakeLists.txt' 'tools/check.sh')
changed=$( { git diff --name-only HEAD -- "${PATHS[@]}"; git ls-files --others --exclude-standard -- "${PATHS[@]}"; } | sort -u)
[ -z "$changed" ] && exit 0

STATE="${MM_CHECK_DIR:-build-check}/.stop-hook"
mkdir -p "$STATE"
fp=$( { git diff HEAD -- "${PATHS[@]}"; while IFS= read -r f; do [ -f "$f" ] && { echo "$f"; cat "$f"; }; done <<<"$changed"; } | sha1sum | cut -d' ' -f1)

[ "$(cat "$STATE/ok" 2>/dev/null)" = "$fp" ] && exit 0
if [ "$(cat "$STATE/blocked" 2>/dev/null)" = "$fp" ]; then
  echo "check-on-stop: tree still red and unchanged since last report - not blocking again." >&2
  exit 0
fi

if out=$(tools/check.sh --static 2>&1); then
  echo "$fp" >"$STATE/ok"
  exit 0
fi
echo "$fp" >"$STATE/blocked"
{
  echo "tools/check.sh failed on your changes (build is -Werror). Fix this before finishing,"
  echo "or - if it cannot be fixed now - stop without further edits and tell the user why."
  echo "$out"
} >&2
exit 2
