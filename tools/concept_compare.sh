#!/usr/bin/env bash
# Renders every view of docs/concept/targets.json in the neutral studio (--studio, --turnaround) plus one empty
# studio frame (the background is the same for every camera) and compares the figures with the concept art.
#   tools/concept_compare.sh [outdir]      default: build/concept
# Writes <outdir>/renders/*.png, <outdir>/sheet.png, metrics.json and summary.txt (docs/concept/PIPELINE.md, phase 0).
# MM_CONCEPT_BUILD=<dir> uses an existing client build instead of building build/.
# MM_CONCEPT_ONLY=<regex> renders and compares only the targets whose name matches (e.g. schuetze).
# MM_CONCEPT_ARGS="<args>" adds client arguments to every render (e.g. "--outfits skulptur").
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

ONLY="${MM_CONCEPT_ONLY:-}"
mapfile -t SHOTS < <(python3 -I - "$TARGETS" "$ONLY" <<'PY'
import json, re, sys
spec = json.load(open(sys.argv[1]))
r = spec["render"]
common = f"--seed {r['seed']} --size {r['size']} --teleport {r['teleport']} --studio --turnaround"
for t in spec["targets"]:
    if not re.search(sys.argv[2], t["name"]):
        continue
    for v in t["views"]:
        print(f"{t['name']}_{v['view']}|{common} --showcase {t['showcase']} --camera {v['yaw']},{r['pitch']},{r['distance']} {t.get('args', '')} {v.get('args', '')}".rstrip())
PY
)

render() {
  local name="$1"; shift
  read -r -a extra <<<"${MM_CONCEPT_ARGS:-}"
  "${RUN[@]}" "$@" "${extra[@]}" --frames 6 --no-hud --no-audio --quality high --bots 0 --figuren-lod 2,1 \
    --screenshot "$OUT/renders/$name.png" >"$OUT/renders/$name.log" 2>&1 \
    || { echo "render failed: $name (see $OUT/renders/$name.log)"; exit 1; }
}

read -r -a first <<<"${SHOTS[0]#*|}"
render leer "${first[@]}" --ohne-figur
for shot in "${SHOTS[@]}"; do
  name="${shot%%|*}"
  read -r -a args <<<"${shot#*|}"
  render "$name" "${args[@]}"
  echo "gerendert: $name"
done

"${MM_CONCEPT_PYTHON:-python3}" -I tools/concept_compare.py compare "$TARGETS" "$OUT/renders" "$OUT" "$ONLY"
echo "Blatt: $OUT/sheet.png"
