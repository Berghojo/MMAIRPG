#!/usr/bin/env bash
# One-shot quality gate: warning-free build (-Werror) + unit tests + client compile check
# + (with GLFW and a display) a render smoke test that compiles every shader on the real driver,
# or with --static an offline gate that never touches the GPU (cppcheck + shader validation on llvmpipe).
# Used by humans, the Claude Code stop hook, subagents and CI. Output is deliberately terse:
# one line per stage on success, the compiler/test output only when something fails.
#
#   tools/check.sh              core + tests, then client (full build if GLFW is installed,
#                               otherwise a -fsyntax-only pass using a fetched GLFW header)
#   tools/check.sh --no-client  core + tests only
#   tools/check.sh --client     require a full client build (fails if GLFW is missing)
#   tools/check.sh --no-render  skip the render smoke test
#   tools/check.sh --static     no GPU: build + tests + cppcheck (vs. tools/cppcheck-baseline.txt) +
#                               every shader built on Mesa llvmpipe (CPU), dumped and validated with
#                               glslangValidator (GL 4.5, vertex+fragment linked). The agents' gate.
#
# Env: MM_CHECK_DIR (default build-check), CXX (compiler for the syntax pass, default c++),
#      MM_SMOKE_TIMEOUT (seconds, default 400: a cold model cache on llvmpipe alone needs about 120).
# All output stays in $MM_CHECK_DIR, so parallel runs in different worktrees don't collide.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
DIR="${MM_CHECK_DIR:-build-check}"
CLIENT=auto
RENDER=1
STATIC=0
for a in "$@"; do
  case "$a" in
    --no-client) CLIENT=off ;;
    --client) CLIENT=full ;;
    --no-render) RENDER=0 ;;
    --static) STATIC=1; RENDER=0 ;;
    -h|--help) sed -n '2,21p' "$0"; exit 0 ;;
    *) echo "unknown option: $a" >&2; exit 2 ;;
  esac
done

WARN="-Wall -Wextra -Wpedantic -Wshadow -Wno-missing-field-initializers"
GEN=(); command -v ninja >/dev/null && GEN=(-G Ninja)
LOG="$DIR/check.log"
SMOKE_TIMEOUT="${MM_SMOKE_TIMEOUT:-400}"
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
test_parts=$(( $(nproc 2>/dev/null || echo 1) > 3 ? 3 : 1 ))
test_jobs=()
for ((part = 0; part < test_parts; ++part)); do
  MM_TEST_PART=$part/$test_parts "$DIR/mm_tests" >"$LOG.$part" 2>&1 &
  test_jobs+=($!)
done
tests_ok=1
for job in "${test_jobs[@]}"; do wait "$job" || tests_ok=0; done
cat "$LOG".[0-9] >"$LOG"; rm -f "$LOG".[0-9]
if [ $tests_ok = 0 ]; then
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
    timeout "$SMOKE_TIMEOUT" "$DIR/mmairpg" --seed 1337 --size 640x360 --frames 5 --no-hud --gl-debug \
      --screenshot "$DIR/smoke.png" >"$LOG" 2>&1
    smoke_status=$?
    if [ $smoke_status = 124 ]; then
      echo "FAIL: render smoke test timed out after ${SMOKE_TIMEOUT}s (MM_SMOKE_TIMEOUT)"; exit 1
    elif [ $smoke_status = 0 ] && ! grep -q "\[GL FEHLER\]" "$LOG"; then
      echo "ok: render smoke test ($(grep -m1 '^OpenGL' "$LOG" | sed 's/.*| //'))"
    else
      grep -E "Fehler|FEHLER|ERROR|error" "$LOG" | grep -vE "libEGL|MESA-LOADER|ZINK" | head -40
      echo "FAIL: render smoke test (full log: $LOG)"; exit 1
    fi
  fi
fi

# --- static 1. cppcheck: only findings missing from tools/cppcheck-baseline.txt fail ------------------
# Findings are compared as "file:id:message" (no line numbers), so edits elsewhere in a file don't
# invalidate the baseline. Intentional cases: "// cppcheck-suppress <id>" on the line above.
# Refresh after fixing baseline entries: MM_CPPCHECK_BASELINE=1 tools/check.sh --static
if [ $STATIC = 1 ]; then
  if ! command -v cppcheck >/dev/null; then
    echo "skip: cppcheck (not installed; e.g. ~/.local/bin/cppcheck)"
  else
    CPPC="$DIR/cppcheck"; mkdir -p "$CPPC/build"
    mapfile -t CSRC < <(find engine game tools tests -name '*.cpp' | sort)
    if ! cppcheck --enable=warning,performance,portability --std=c++20 --language=c++ --inline-suppr \
          -I. --suppress='*:*third_party/*' -j "$(nproc 2>/dev/null || echo 4)" --quiet --cppcheck-build-dir="$CPPC/build" \
          --template='{file}:{line}:{severity}:{id}:{message}' "${CSRC[@]}" 2>"$CPPC/findings.txt"; then
      cat "$CPPC/findings.txt" | head -40; echo "FAIL: cppcheck did not run"; exit 1
    fi
    awk '{m=$0; for (i = 0; i < 4; i++) sub(/^[^:]*:/,"",m); split($0,a,":"); print a[1]":"a[4]":"m}' "$CPPC/findings.txt" | sort >"$CPPC/keys.txt"
    if [ "${MM_CPPCHECK_BASELINE:-0}" = 1 ]; then cp "$CPPC/keys.txt" tools/cppcheck-baseline.txt; fi
    sort tools/cppcheck-baseline.txt 2>/dev/null | comm -23 "$CPPC/keys.txt" - >"$CPPC/new.txt"
    if [ -s "$CPPC/new.txt" ] || grep -q ":internalAstError:\|:syntaxError:" "$CPPC/findings.txt"; then
      while IFS=: read -r f id _; do grep -F "$f:" "$CPPC/findings.txt" | grep -F ":$id:"; done <"$CPPC/new.txt" | sort -u
      grep ":internalAstError:\|:syntaxError:" "$CPPC/findings.txt"
      echo "FAIL: cppcheck ($(wc -l <"$CPPC/new.txt") new findings; fix them or add '// cppcheck-suppress <id>')"; exit 1
    fi
    echo "ok: cppcheck (${#CSRC[@]} files, $(wc -l <"$CPPC/keys.txt") baselined findings)"
  fi
fi

# --- static 2. shaders: built on llvmpipe (CPU, never the GPU), dumped, validated by glslang ---------
# Runs mmairpg --dump-shaders for two presets (+ dungeon boss + showcase): every Shader is compiled and
# linked by Mesa (a failure exits non-zero), then each program is re-validated by glslangValidator as
# desktop GLSL 4.50 with its stages linked (-l: vertex/fragment interface mismatches). Coverage check:
# each run must dump at least as many programs as the source has Shader constructions.
GLSL_WARN_IGNORE="${MM_GLSL_WARN_IGNORE:-^$}"   # regex of glslang WARNING lines to tolerate
if [ $STATIC = 1 ]; then
  if [ "$build_client" != ON ]; then
    echo "skip: shader validation (client not built: GLFW missing)"
  elif [ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    echo "skip: shader validation (no DISPLAY / WAYLAND_DISPLAY for the llvmpipe context)"
  else
    SH="$DIR/shaders"; rm -rf "$SH"; mkdir -p "$SH"
    sites=$(( $(grep -rhE 'make_unique<Shader>\(' engine game | wc -l) + $(grep -rhE '^\s*(mm::)?Shader\s+[A-Za-z_]+\s*[;{]' --include=*.hpp engine game | wc -l) ))
    runs=("potato" "ultra --simulate boss --showcase all")
    for r in "${runs[@]}"; do
      q=${r%% *}; out="$SH/$q"
      # shellcheck disable=SC2086
      if ! env -u GALLIUM_DRIVER -u MESA_D3D12_DEFAULT_ADAPTER_NAME LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe \
           timeout 300 "$DIR/mmairpg" --seed 1337 --size 320x180 --gl-debug --quality $r --dump-shaders "$out" \
           >"$SH/$q.log" 2>&1 || grep -q "\[GL FEHLER\]" "$SH/$q.log"; then
        grep -E "Fehler|FEHLER|ERROR|error" "$SH/$q.log" | grep -vE "libEGL|MESA-LOADER|ZINK" | head -40
        echo "FAIL: shaders on llvmpipe (--quality $r; full log: $SH/$q.log)"; exit 1
      fi
      if ! grep -q '^OpenGL:.*llvmpipe' "$SH/$q.log"; then
        grep -m1 '^OpenGL' "$SH/$q.log"; echo "FAIL: shader run did not get llvmpipe (refusing to use a GPU)"; exit 1
      fi
      n=$(find "$out" -type f | sed 's/\.[a-z]*$//' | sort -u | wc -l)
      if [ "$n" -lt "$sites" ]; then
        echo "FAIL: shader coverage --quality $r: $n programs dumped, $sites Shader constructions in the source"
        echo "      (a program built only later/conditionally: make it build while loading or add a run here)"; exit 1
      fi
    done
    if ! command -v glslangValidator >/dev/null; then
      echo "ok: shaders on llvmpipe ($n programs per run, glslang validation skipped)"
      echo "skip: glslang validation (glslangValidator not installed; e.g. ~/.local/bin)"
    else
      : >"$SH/glslang.txt"; bad=0; total=0
      while IFS= read -r p; do
        total=$((total + 1))
        res=$(glslangValidator -l "$p".* 2>&1); rc=$?
        msgs=$(grep -E "ERROR|WARNING" <<<"$res" | grep -vE "$GLSL_WARN_IGNORE")
        if [ $rc != 0 ] || [ -n "$msgs" ]; then
          bad=$((bad + 1)); { echo "== $p (exit $rc)"; grep -vE '^\S+\.(vert|frag|comp)$' <<<"$res"; } >>"$SH/glslang.txt"
        fi
      done < <(find "$SH" -type f -name '*.*.*' | sed 's/\.[a-z]*$//' | sort -u)
      if [ $bad != 0 ]; then
        head -60 "$SH/glslang.txt"; echo "FAIL: glslang ($bad of $total programs; full output: $SH/glslang.txt)"; exit 1
      fi
      echo "ok: shaders ($total programs from ${#runs[@]} runs on llvmpipe, $sites constructions in source; glslang GL 4.50 linked)"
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
