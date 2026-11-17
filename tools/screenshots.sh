#!/usr/bin/env bash
# Build the client and render a fixed set of headless screenshots (needs GLFW + OpenGL 4.5).
#   tools/screenshots.sh [outdir]      default: build/shots
# Images are rendered without overlays; a final --profile run prints GPU pass timings. GL debug
# output goes to <outdir>/<scene>.log. Uses tools/gpu-env.sh (WSL: d3d12 driver on the discrete GPU).
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
OUT="${1:-build/shots}"
# CI (software rendering) uses fewer/smaller frames: MM_SHOTS_SIZE, MM_SHOTS_FRAMES, MM_SHOTS_PROFILE=0
SIZE="${MM_SHOTS_SIZE:-1280x720}"
FRAMES="${MM_SHOTS_FRAMES:-90}"
BOSS_FRAMES="${MM_SHOTS_BOSS_FRAMES:-270}"  # ~4.5 s: the boss has started her first telegraph
mkdir -p "$OUT"
# shellcheck source=tools/gpu-env.sh
. tools/gpu-env.sh
GEN=(); command -v ninja >/dev/null && GEN=(-G Ninja)

cmake -S . -B build "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release -DMM_BUILD_CLIENT=ON >"$OUT/build.log" 2>&1 \
  && cmake --build build -j "$(nproc 2>/dev/null || echo 4)" --target mmairpg >>"$OUT/build.log" 2>&1 \
  || { echo "UNAVAILABLE: client build failed (GLFW / X11 dev files missing?) - see $OUT/build.log"; tail -5 "$OUT/build.log"; exit 3; }

# name | arguments   (keep stable so runs are comparable)
SCENES=(
  # the spawn is the steam city's plaza (noon/dusk/night/combat show the city); meadow moved outside
  "meadow|--time 8.5 --teleport 252,-180 --camera 30,12,5"
  "noon|--time 12.5 --camera 200,20,6"
  "dusk|--time 17.5 --camera 120,10,5"
  "night|--time 23.0 --camera 60,15,5"
  "combat|--time 10.0 --simulate combat --camera 330,14,5.5"
  # one scene per terrain material (seed 1337)
  "forest|--time 11.0 --teleport 188,-148 --camera 40,14,5"
  "cliff|--time 14.0 --teleport 124,-188 --camera 0,8,7"
  "beach|--time 16.0 --teleport -431,813 --camera 90,15,6"
  "snow|--time 12.0 --teleport 491,-411 --camera 180,12,6"
  # steam city: a tram avenue at dusk, an overview of the district
  "city|--time 18.2 --teleport 282,200 --camera 0,6,6"
  "cityview|--time 9.5 --camera 210,35,220"
  # townsfolk: the busy market square, a hostile on the square (watch engages, crowd flees)
  "npcs|--time 11.0 --camera 200,22,20"
  "town|--time 16.0 --simulate town --camera 120,14,11 --frames $BOSS_FRAMES"
  # instance
  "dungeon|--time 15.0 --simulate dungeon --camera 180,20,7"
  "boss|--time 15.0 --simulate boss --camera 180,24,9 --frames $BOSS_FRAMES"
)
status=0
for s in "${SCENES[@]}"; do
  name="${s%%|*}"; args="${s#*|}"
  # shellcheck disable=SC2086
  if ./build/mmairpg --seed 1337 --size "$SIZE" --frames "$FRAMES" --no-hud --gl-debug \
       --screenshot "$OUT/$name.png" $args >"$OUT/$name.log" 2>&1; then
    echo "ok: $name -> $OUT/$name.png"
  else
    status=1
    echo "FAIL: $name"; tail -8 "$OUT/$name.log"
  fi
  grep -E "\[GL (FEHLER|Hinweis)\]" "$OUT/$name.log" | head -5 | sed 's/^/   /'
done

# GPU timings (overlay visible in this image only)
if [ "${MM_SHOTS_PROFILE:-1}" = 1 ] && ./build/mmairpg --seed 1337 --size 1600x900 --frames 240 --no-hud --profile --time 8.5 --teleport 252,-180 --camera 30,12,5 \
     --screenshot "$OUT/profile.png" >"$OUT/profile.log" 2>&1; then
  echo "renderer: $(grep -m1 '^OpenGL' "$OUT/profile.log" | sed 's/.*| //')"
  sed -n '/GPU gesamt/,$p' "$OUT/profile.log"
fi
exit $status
