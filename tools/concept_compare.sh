#!/usr/bin/env bash
# Renders every view of docs/concept/targets.json three times (figure, figure without cast shadow, --ohne-figur)
# and compares it with the concept art.
#   tools/concept_compare.sh [outdir]      default: build/concept
# Writes <outdir>/renders/*.png, <outdir>/sheet.png, metrics.json and summary.txt (docs/concept/PIPELINE.md, phase 0).
# MM_CONCEPT_BUILD=<dir> uses an existing client build instead of building build/.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
OUT="${1:-build/concept}"
TARGETS=docs/concept/targets.json
mkdir -p "$OUT/renders"
# shellcheck source=tools/gpu-env.sh
. tools/gpu-env.sh

BUILD="${MM_CONCEPT_BUILD:-}"
if [ -z "$BUILD" ]; then
  BUILD=build
  GEN=(); command -v ninja >/dev/null && GEN=(-G Ninja)
  cmake -S . -B build "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release -DMM_BUILD_CLIENT=ON >"$OUT/build.log" 2>&1 \
    && cmake --build build -j "$(nproc 2>/dev/null || echo 4)" --target mmairpg >>"$OUT/build.log" 2>&1 \
    || { echo "UNAVAILABLE: client build failed (GLFW / X11 dev files missing?) - see $OUT/build.log"; tail -5 "$OUT/build.log"; exit 3; }
fi

RUN=("$BUILD/mmairpg")
if [ -z "${DISPLAY:-}" ] && command -v xvfb-run >/dev/null; then
  RUN=(xvfb-run -a -s "-screen 0 1920x1080x24" "$BUILD/mmairpg")
fi

mapfile -t SHOTS < <(python3 -I - "$TARGETS" <<'PY'
import json, sys
spec = json.load(open(sys.argv[1]))
r = spec["render"]
common = f"--seed {r['seed']} --size {r['size']} --time {r['time']} --teleport {r['teleport']} --belichtung {r['exposure']}"
for t in spec["targets"]:
    for v in t["views"]:
        print(f"{t['name']}_{v['view']}|{common} --showcase {t['showcase']} --camera {v['yaw']},{r['pitch']},{r['distance']}")
PY
)

for shot in "${SHOTS[@]}"; do
  name="${shot%%|*}"
  read -r -a args <<<"${shot#*|}"
  for variant in "" "_maske" "_leer"; do
    extra=()
    [ "$variant" = "_maske" ] && extra=(--figur-ohne-schatten --maskenlicht)
    [ "$variant" = "_leer" ] && extra=(--ohne-figur --maskenlicht)
    "${RUN[@]}" "${args[@]}" "${extra[@]}" --frames 6 --no-hud --no-audio --quality high --bots 0 --figuren-lod 2,1 \
      --screenshot "$OUT/renders/$name$variant.png" >"$OUT/renders/$name$variant.log" 2>&1 \
      || { echo "render failed: $name$variant (see $OUT/renders/$name$variant.log)"; exit 1; }
  done
  echo "gerendert: $name"
done

python3 -I tools/concept_compare.py compare "$TARGETS" "$OUT/renders" "$OUT"
echo "Blatt: $OUT/sheet.png"
