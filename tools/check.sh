#!/usr/bin/env bash
# One-shot quality gate: warning-free build (-Werror) + unit tests + client compile check
# + (with GLFW and a display) a render smoke test that compiles every shader on the real driver.
# Used by humans, the Claude Code stop hook, subagents and CI. Output is deliberately terse:
# one line per stage on success, the compiler/test output only when something fails.
#
#   tools/check.sh              core + tests, then client (full build if GLFW is installed,
#                               otherwise a -fsyntax-only pass using a fetched GLFW header)
#   tools/check.sh --no-client  core + tests only
#   tools/check.sh --client     require a full client build (fails if GLFW is missing)
#   tools/check.sh --no-render  skip the render smoke test
#
# Env: MM_CHECK_DIR (default build-check), CXX (compiler for the syntax pass, default c++).
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
DIR="${MM_CHECK_DIR:-build-check}"
CLIENT=auto
RENDER=1
for a in "$@"; do
  case "$a" in
    --no-client) CLIENT=off ;;
    --client) CLIENT=full ;;
    --no-render) RENDER=0 ;;
    -h|--help) sed -n '2,14p' "$0"; exit 0 ;;
    *) echo "unknown option: $a" >&2; exit 2 ;;
  esac
done

WARN="-Wall -Wextra -Wpedantic -Wshadow -Wno-missing-field-initializers"
GEN=(); command -v ninja >/dev/null && GEN=(-G Ninja)
LOG="$DIR/check.log"
mkdir -p "$DIR"

fail() { echo "FAIL: $1"; [ -s "$LOG" ] && grep -E "error|Error|FAIL|fehlgeschlagen|warning" "$LOG" | head -60; [ -s "$LOG" ] && echo "(full log: $LOG)"; exit 1; }

have_glfw=0
if pkg-config --exists glfw3 2>/dev/null || [ -f /usr/include/GLFW/glfw3.h ] || [ -f /usr/local/include/GLFW/glfw3.h ]; then
  have_glfw=1
fi
[ "$CLIENT" = full ] && [ $have_glfw = 0 ] && { echo "FAIL: --client requested but GLFW development files are not installed"; exit 1; }
build_client=OFF
[ "$CLIENT" != off ] && [ $have_glfw = 1 ] && build_client=ON

# --- 1. configure + build (warnings are errors) -------------------------------------------------
if ! cmake -S . -B "$DIR" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release -DMM_BUILD_TESTS=ON \
      -DMM_BUILD_CLIENT=$build_client -DCMAKE_CXX_FLAGS=-Werror >"$LOG" 2>&1; then
  fail "cmake configure"
fi
if ! cmake --build "$DIR" -j "$(nproc 2>/dev/null || echo 4)" >"$LOG" 2>&1; then
  fail "build (-Werror)"
fi
echo "ok: build (client=$build_client, -Werror)"

# --- 2. unit tests --------------------------------------------------------------------------------
if ! "$DIR/mm_tests" >"$LOG" 2>&1; then
  grep -A2 -E "^\s*FAIL" "$LOG" | head -60; tail -1 "$LOG"
  echo "FAIL: unit tests (full log: $LOG)"; exit 1
fi
echo "ok: tests ($(cat tests/*.cpp | grep -cE '^\s*TEST\(') registered)"

# --- 3. render smoke test: a few headless frames on the GPU (shaders compile + link, no GL errors) -----
if [ "$build_client" = ON ] && [ $RENDER = 1 ]; then
  if [ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    echo "skip: render smoke test (no DISPLAY / WAYLAND_DISPLAY)"
  else
    # shellcheck source=tools/gpu-env.sh
    . tools/gpu-env.sh
    if timeout 120 "$DIR/mmairpg" --seed 1337 --size 640x360 --frames 5 --no-hud --gl-debug \
         --screenshot "$DIR/smoke.png" >"$LOG" 2>&1 && ! grep -q "\[GL FEHLER\]" "$LOG"; then
      echo "ok: render smoke test ($(grep -m1 '^OpenGL' "$LOG" | sed 's/.*| //'))"
    else
      grep -E "Fehler|FEHLER|ERROR|error" "$LOG" | grep -vE "libEGL|MESA-LOADER|ZINK" | head -40
      echo "FAIL: render smoke test (full log: $LOG)"; exit 1
    fi
  fi
fi

# --- 4. client compile check without GLFW ----------------------------------------------------------
if [ "$CLIENT" = auto ] && [ $have_glfw = 0 ]; then
  INC="$DIR/glfw-include"
  if [ ! -f "$INC/GLFW/glfw3.h" ]; then
    mkdir -p "$INC/GLFW"
    if ! curl -fsSL https://raw.githubusercontent.com/glfw/glfw/3.4/include/GLFW/glfw3.h -o "$INC/GLFW/glfw3.h" 2>/dev/null; then
      rm -f "$INC/GLFW/glfw3.h"
      echo "skip: client compile check (GLFW not installed and header download failed)"
      exit 0
    fi
  fi
  # client sources = everything listed in the mm_gfx library and the mmairpg executable
  mapfile -t SRCS < <(awk '/add_library\(mm_gfx|add_executable\(mmairpg/{on=1} on{for(i=1;i<=NF;i++) if($i ~ /\.cpp/){s=$i; gsub(/[()]/,"",s); print s}} on && /\)/{on=0}' CMakeLists.txt)
  : >"$LOG"
  printf '%s\n' "${SRCS[@]}" | xargs -P "$(nproc 2>/dev/null || echo 4)" -I{} \
    sh -c "${CXX:-c++} -std=c++20 -fsyntax-only $WARN -Werror -I. -isystem '$INC' '{}' >>'$LOG' 2>&1 || echo 'FAILED {}' >>'$LOG'"
  if grep -q "FAILED" "$LOG"; then fail "client compile check"; fi
  echo "ok: client compile check (${#SRCS[@]} files, -fsyntax-only, not linked)"
fi
exit 0
