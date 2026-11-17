#!/usr/bin/env bash
# Startet MMAIRPG: waehlt die GPU (tools/gpu-env.sh), baut bei Bedarf inkrementell (Release, build/)
# und startet das Spiel. Alle weiteren Argumente gehen unveraendert an das Spiel.
#
#   ./start.sh                         Standardwelt (Seed 1337)
#   ./start.sh --quality potato        niedrigste Stufe (Zielhardware RTX 2060)
#   ./start.sh --simulate dungeon      direkt in die Instanz
#   ./start.sh --no-build ...          ohne Bauen starten
#   ./start.sh --software ...          Software-Rendering (llvmpipe, langsam, ohne GPU)
#   ./start.sh --help                  alle Spiel-Optionen
#
# Env: MM_BUILD_DIR (Standard build), MM_GPU (siehe tools/gpu-env.sh).
set -euo pipefail
cd "$(dirname "$0")"

# "wsl ./start.sh" from Windows runs without a login shell, so ~/.profile is not read: add the usual
# user tool directories (cmake/ninja installed via pip/uv/pipx live there).
for d in "$HOME/.local/bin" "$HOME/bin" /usr/lib/wsl/lib; do
  case ":$PATH:" in *":$d:"*) ;; *) [ -d "$d" ] && PATH="$d:$PATH" ;; esac
done
export PATH
for t in cmake c++; do
  command -v "$t" >/dev/null 2>&1 || { echo "Fehler: '$t' nicht gefunden (PATH=$PATH)." >&2; exit 1; }
done

build=1
args=()
for a in "$@"; do
  case "$a" in
    --no-build) build=0 ;;
    --software) export MM_GPU=software ;;
    *) args+=("$a") ;;
  esac
done
[ ${#args[@]} -eq 0 ] && args=(--seed 1337)

DIR="${MM_BUILD_DIR:-build}"
BIN="$DIR/mmairpg"

if [ "$build" = 1 ]; then
  if [ ! -f "$DIR/CMakeCache.txt" ]; then
    gen=()
    command -v ninja >/dev/null 2>&1 && gen=(-G Ninja)
    echo "Konfiguriere $DIR ..."
    cmake -S . -B "$DIR" "${gen[@]}" -DCMAKE_BUILD_TYPE=Release
  fi
  echo "Baue (inkrementell) ..."
  cmake --build "$DIR" -j --target mmairpg
elif [ ! -x "$BIN" ]; then
  echo "Fehler: $BIN fehlt. Ohne --no-build starten, dann wird gebaut." >&2
  exit 1
fi

# shellcheck source=tools/gpu-env.sh
. tools/gpu-env.sh
exec "$BIN" "${args[@]}"
