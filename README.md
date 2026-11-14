# MMAIRPG – C++-Spiel mit eigener 3D-Engine

Ein prozedurales Roguelike-MMO in **C++20** mit selbst geschriebener **3D-Engine auf OpenGL 3.3 Core**.
Einzige externe Abhängigkeit ist **GLFW** (Fenster und Input). Alles andere ist selbst gebaut: OpenGL-Loader,
Voxel-Mesher, Renderer mit Schatten, HDR und Bloom, Pixel-Schrift, PNG-Encoder und Test-Framework. Es gibt
**kein einziges Asset**: Welt, Texturen, Figuren, Licht und Namen entstehen prozedural.

| Tag | Nacht – Bots mit Fackeln |
|---|---|
| ![Tag](docs/screenshots/day.png) | ![Nacht](docs/screenshots/night.png) |
| **Ruine bei Nacht (Wandfackeln, Bloom)** | **Schlucht im Gebirge mit Lava** |
| ![Ruine](docs/screenshots/ruin-night.png) | ![Höhle](docs/screenshots/cave.png) |

## Bauen & Starten

```bash
# Linux: sudo apt install build-essential cmake libglfw3-dev   (sonst lädt CMake GLFW automatisch)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/mmairpg --seed 1337 --name Josh
ctest --test-dir build --output-on-failure
```

Getestet mit GCC 13 und Clang unter Linux, warnungsfrei mit `-Wall -Wextra -Wpedantic -Wshadow`.
Der Code ist für MSVC/Windows und macOS ausgelegt, dort aber noch ungetestet.

**Steuerung:** WASD/Pfeile laufen (relativ zur Kamera) · in ein Monster laufen = angreifen ·
Leertaste graben/Baum fällen · T Fackel setzen · Q/E Kamera drehen · Mausrad/+/- Zoom ·
L Schatten · B Bloom · F Fog-of-War · N Zeitraffer · H Stats · F1 HUD · Enter Chat · Esc Ende

**Kommandozeile:** `--seed <zahl|text>` `--name` `--size 1600x900` `--no-vsync`, für Tests/CI:
`--screenshot out.png --frames N --teleport x,z --time 0..1 --camera <grad>,<abstand> --no-hud`.
Damit rendert das Spiel unsichtbar, speichert ein PNG und beendet sich, auch ohne GPU (z. B. mit `xvfb-run`).

## Die 3D-Engine

**Welt als Voxel-Geometrie** (`engine/gfx3d/chunk_mesher`)
- Jede Kachel wird zu einer Säule: Terrassen-Gelände aus der Höhenkarte, Mauern und Klippen, Flüssigkeiten,
  gekreuzte Pflanzen-Quads, Decals und eigene Modelle (Bäume, Fackeln) über registrierbare Callbacks.
- Verdeckte Flächen werden weggelassen; **Voxel-Ambient-Occlusion** pro Ecke, mit gedrehter Diagonale gegen Artefakte.
- Texturen kommen aus dem prozeduralen Atlas als **Textur-Array mit Mipmaps** (eine Ebene pro Sprite).
- Der Mesher läuft nur auf der CPU und ist deshalb ohne GPU testbar.

**Renderer** (`engine/gfx3d/renderer3d`)
1. **Schatten:** Sonne bzw. Mond als orthografische Shadow-Map 2048², auf Texel ausgerichtet gegen Flimmern, 3×3-PCF.
2. **Szene in HDR (RGBA16F):** prozeduraler Himmel mit Sonne, Mond und Sternen, Gelände, Entities, Wasser, Partikel.
3. **Bloom:** weicher Schwellwert, dann 5-stufige Down-/Up-Sample-Kette.
4. **Ausgabe:** ACES-Tonemapping, Gamma, Vignette, Dithering.

- **Beleuchtung:** Sonne/Mond, Himmel/Boden-Hemisphäre, bis zu 24 Punktlichter pro Frame (Fackeln, Lava,
  Kristalle, Laterne). Wände verdecken Fackellicht über einen 2D-Raymarch durch das Kachelraster.
- **Höhlen:** ein „Dach“-Kanal dunkelt Gebirgsinneres ab; Distanznebel in der Himmelsfarbe.
- **Fog-of-War in 3D:** sichtbar, erinnert (entsättigt) oder unbekannt, pro Fragment aus dem Kachelraster.
- **Wasser:** Wellen im Vertex-Shader, Fresnel-Spiegelung des Himmels, Sonnen-Glanzlicht, transparent.
- **Entities:** instanzierte Boxen, alle in einem Draw Call. Voxel-Figuren mit Laufanimation, Angriffsstoß,
  Treffer-Blitz, flatternden Fledermäusen und hüpfenden Schleimen.
- **Kamera:** Orbit-Kamera mit kamera-relativem Rendering (`double` auf der CPU, `float` auf der GPU) und
  Frustum-Culling pro Chunk. Sie steigt automatisch steiler, wenn Gelände den Spieler verdecken würde;
  Baumkronen vor dem Spieler werden gerastert ausgeblendet.
- **Streaming:** Chunk-Meshes werden gecacht und nur bei Änderung neu gebaut, höchstens 4 pro Frame
  (nächste zuerst), ungenutzte werden verworfen.

**Spiel & Netzwerk**
- Deterministische Weltgenerierung aus dem Seed (Simplex-Noise): Ozeane, Strände, Hügel, Wälder, Gebirge mit
  Schluchten, Lava, Kristalle, Ruinen. Spieleränderungen werden als „Seed + Diffs“ gespeichert.
- Field of View per Recursive Shadowcasting; Roguelike-Bewegung auf dem Raster mit flüssiger Animation.
- Autoritative Server-Simulation (`LocalServer`) mit Snapshots, Interpolation, Client-Prediction, AOI, Bots,
  Monster-KI, Kampf und Chat. Server und Tests linken keine Grafik und laufen headless.
- HUD in der Engine: Stats, Chat, Minimap, Namen, HP-Balken, Sprechblasen, Schadenszahlen (5×7-Pixelfont, UTF-8).

## Architektur

```
engine/
  core/      math, vecmath (Vec3/Mat4/Frustum), rng, noise
  world/     chunk (+ Höhen), tiles (2D- & 3D-Eigenschaften), world (Seed+Diffs), fov
  net/       protocol, interpolation
  gfx/       gl (eigener Loader), shader, texture, atlas, image (PNG), sprite_batch, font, camera (2D/UI)
  gfx3d/     mesh_builder, chunk_mesher        (CPU, testbar ohne GPU)
             gpu_resources, renderer3d, shaders3d, camera3d, particles3d
  platform/  window (GLFW: Kontext, Input, HiDPI, Readback)
game/
  content/   tiles, art (alle Texturen als Code), models (Bäume, Fackeln), worldgen, names
  sim/       local_server
  ui/        hud
  characters.cpp (Voxel-Figuren), game.cpp, main.cpp
tests/       25 Tests: Mathe/Frustum, Mesher, Weltgenerierung, FOV, Atlas, Netz/Server
web/         früherer 2D-Prototyp (TypeScript/WebGL2)
```

CMake-Targets: `mm_core` (Engine ohne GPU, inkl. Mesher) → `mm_game_logic` → `mm_gfx` (OpenGL/GLFW) → `mmairpg`.

## Nächste Schritte

- Echter Netzwerk-Transport (UDP/ENet oder WebSocket) und ein eigenständiges Server-Programm.
- Höhlen mit echter Decke (mehrere Ebenen), Greedy Meshing und Hintergrund-Thread fürs Meshing.
- Kaskadierte Shadow-Maps, SSAO, volumetrisches Licht, Inventar, Items und Quests.
