#!/usr/bin/env bash
# GPU benchmark of the quality presets over fixed scenes (needs a built client, see tools/check.sh).
#   tools/bench.sh [presets...]        default: potato low medium high
# Env: MM_GPU=<adapter substring>  e.g. MM_GPU=AMD to measure the integrated GPU (low-end proxy),
#      MM_BENCH_SIZE (default 1280x720), MM_BENCH_BIN (default build-check/mmairpg).
# Prints GPU ms per frame (total / shadows / main scene) from the renderer's own GPU timers.
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
# shellcheck source=tools/gpu-env.sh
. tools/gpu-env.sh
BIN="${MM_BENCH_BIN:-build-check/mmairpg}"
SIZE="${MM_BENCH_SIZE:-1280x720}"
[ -x "$BIN" ] || { echo "missing $BIN - run tools/check.sh first"; exit 1; }
PRESETS=("$@")
[ ${#PRESETS[@]} -eq 0 ] && PRESETS=(potato low medium high)
SCENES=(
  # the spawn is in the steam city since feat/steam-city: meadow and forest moved outside the district
  "meadow|--time 8.5 --teleport 252,-180 --camera 30,12,5"
  "forest|--time 11 --teleport 188,-148 --camera 40,14,5"
  "city|--time 18.2 --teleport 282,200 --camera 0,6,6"
  "cityview|--time 9.5 --camera 210,35,220"
  "npcs|--time 11 --camera 200,22,20"
  "combat|--time 10 --simulate combat --camera 330,14,5.5"
  "dungeon|--time 15 --simulate dungeon --camera 180,20,7"
  "boss|--time 15 --simulate boss --camera 180,24,9"
)
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
printf "%-8s %-8s %8s %8s %8s\n" preset scene total shadow scene
for q in "${PRESETS[@]}"; do
  for s in "${SCENES[@]}"; do
    name="${s%%|*}"; args="${s#*|}"
    # shellcheck disable=SC2086
    out=$("$BIN" --seed 1337 --size "$SIZE" --frames 240 --no-hud --profile --quality "$q" $args --screenshot "$TMP/x.png" 2>&1)
    [ -z "${renderer:-}" ] && renderer=$(grep -m1 '^OpenGL' <<<"$out" | sed 's/.*| //')
    ms() { grep -m1 "$1" <<<"$out" | awk '{print $(NF-1)}'; }
    printf "%-8s %-8s %8s %8s %8s\n" "$q" "$name" "$(ms 'GPU gesamt')" "$(ms 'GPU Schatten')" "$(ms 'GPU Szene')"
  done
done
echo "renderer: ${renderer:-?}, $SIZE, GPU ms/frame (60 fps = 16.7)"
