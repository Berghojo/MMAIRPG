# MMAIRPG – eigene C++-Grafik-Engine für ein prozedurales Roguelike-MMO

Eine von Grund auf selbst geschriebene 2D-Engine in **C++20 + OpenGL 3.3 Core**.
Einzige externe Abhängigkeit ist **GLFW** (Fenster & Input). Alles andere ist selbst gebaut:
OpenGL-Loader, Renderer, Pixel-Schrift, PNG-Encoder, Test-Framework – und es gibt **kein einziges
Bild-Asset**: Welt, Pixel-Art, Licht, Partikel und Namen entstehen prozedural.

| Tag | Nacht in einer Ruine |
|---|---|
| ![Tag](docs/screenshots/day.png) | ![Nacht](docs/screenshots/ruin-night.png) |
| **Höhle mit Lava & Kristallen** | **Mehrspieler: Chat, Fackel, Kampf** |
| ![Höhle](docs/screenshots/cave.png) | ![Mehrspieler](docs/screenshots/multiplayer.png) |

## Bauen & Starten

```bash
# Linux: sudo apt install build-essential cmake libglfw3-dev   (GLFW wird sonst automatisch geladen)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/mmairpg --seed 1337 --name Josh
ctest --test-dir build --output-on-failure        # oder ./build/mm_tests
```

Getestet mit GCC 13 und Clang unter Linux (warnungsfrei mit `-Wall -Wextra -Wpedantic -Wshadow`); der Code ist
für MSVC/Windows und macOS ausgelegt, dort aber noch ungetestet. Wird kein installiertes GLFW gefunden,
holt CMake es per `FetchContent`. Ohne GPU-Teil baut `-DMM_BUILD_CLIENT=OFF` nur Kern, Server-Logik und Tests.

**Steuerung:** WASD/Pfeile bewegen · in ein Monster laufen = angreifen · Leertaste/E graben bzw. Baum fällen ·
T Fackel setzen · Mausrad/+/- Zoom · L Licht · F Fog-of-War · N Zeitraffer · H Stats · F1 HUD · Enter Chat · Esc Ende

**Kommandozeile:** `--seed <zahl|text>` `--name` `--size 1600x900` `--zoom 1-8` `--no-vsync` sowie für
Headless-Tests/CI `--screenshot out.png --frames N --teleport x,y --time 0..1 --no-hud`
(rendert unsichtbar, speichert ein PNG und beendet sich – z. B. mit `xvfb-run` ohne GPU).

## Was die Engine kann

**Rendering**
- **Instanziertes Chunk-Rendering:** jeder 32×32-Chunk ist *ein* statischer Instanz-Buffer (12 Byte pro Tile)
  = *ein* Draw Call; neu gebaut nur, wenn sich Version oder Identität des Chunks ändert.
  Animationen (Wasser, Lava, Fackeln) laufen im Vertex-Shader, Wände bekommen automatisch 3/4-Frontflächen.
- **Kamera-relatives Rendering:** Positionen gehen relativ zu einem groben Render-Ursprung als `float` auf die GPU,
  auf der CPU sind sie `double` – exakte Darstellung auch Millionen Tiles vom Ursprung entfernt.
- **Pixelgenau:** ganzzahliger Zoom, Pixel-Snapping von Kamera und Sprites, Korrektur ungerader Fenstergrößen, HiDPI.
- **2D-Licht mit Schatten:** instanzierte Punktlichter (additiv, halbe Auflösung, Flackern); Schatten per
  Raymarching durch eine Tile-Okklusionstextur.
- **Tag/Nacht & Höhlen:** Umgebungslicht mit Dämmerung; ein „Dach“-Kanal pro Tile macht Höhlen dunkel und lässt
  am Eingang weich Tageslicht herein.
- **Fog-of-War:** sichtbar / erforscht / unbekannt in getrennten Kanälen, weich gefiltert, ohne Übergangssäume.
- **Composite-Pass:** Szene × (Ambient + Licht) mit Over-Bright-Reserve, Vignette, Dithering.
- **Sprite-Batch** (bis 16k Instanzen pro Draw Call), **Partikel**, **5×7-Pixel-Font** (als ASCII-Art im Code,
  inkl. Umlaute, UTF-8), **prozeduraler Textur-Atlas** mit `Painter`-API.
- **Eigener GL-Loader:** nur die benötigten Typen, Konstanten und ~55 Funktionen per X-Makro – kein glad/GLEW.

**Welt**
- **Deterministische Chunk-Generierung** aus `(seed, chunkX, chunkY)` mit Simplex-Noise (fBm + Ridged):
  Ozeane, Strände, Wiesen, Wälder, Gebirge mit Tunneln und Kavernen, Lava, Kristalle, Ruinen.
- **„Seed + Diffs“:** Spieleränderungen sind sparse Diffs, die nach jeder (Neu-)Generierung angewendet werden;
  Chunks können jederzeit entladen werden. Ein Server überträgt nie die Welt, nur Seed und Änderungen.
- **Field of View** per Recursive Shadowcasting; Sichtblockade und Lichtschatten getrennt konfigurierbar.

**Netzwerk (MMO-Grundlage)**
- Protokoll als `std::variant`-Nachrichten und eine `Connection`-Schnittstelle (Socket-Transport austauschbar).
- **Snapshot-Interpolation** mit Uhrensync für fremde Entities, **Client-Prediction** für den eigenen Spieler.
- `LocalServer`: autoritative Server-Simulation ohne GPU-Abhängigkeit (10-Hz-Snapshots, simulierte Latenz,
  AOI-Interest-Management, Bots mit Chat, Monster-KI, Kampf, Respawn, Validierung von Zügen/Änderungen).

## Architektur

```
engine/                       # wiederverwendbar, spielunabhängig
  core/      math, rng (Hashing + sfc32), noise (Simplex)
  world/     chunk, tiles (Registry), world (Seed+Diffs), fov
  net/       protocol, interpolation
  gfx/       gl (Loader), shader, texture, camera, atlas, color, image (PNG)
             sprite_batch, font, particles
             tilemap_renderer, light_renderer, world_renderer (Frame-Pipeline)
  platform/  window (GLFW: Kontext, Input, HiDPI, Readback)
game/
  content/   tiles, art (alle Sprites als Code), worldgen, names
  sim/       local_server
  ui/        hud (Stats, Chat, Minimap – in-engine gerendert)
  game.cpp, main.cpp
tests/       eigenes Mini-Framework, 21 Tests
web/         früherer TypeScript/WebGL2-Prototyp derselben Engine
```

CMake-Targets: `mm_core` (Engine ohne GPU) → `mm_game_logic` (Inhalt + Server) → `mm_gfx` (OpenGL/GLFW) → `mmairpg`.
Server und Tests linken **nur** `mm_core`/`mm_game_logic` und laufen damit headless.

### Frame-Pipeline

```
1. Szene     Tilemap (1 Draw Call / Chunk) + Entities/Partikel      -> RenderTarget (volle Auflösung)
2. Licht     alle Lichter instanziert, additiv, mit Schatten         -> RenderTarget (halbe Auflösung)
3. Composite Szene × (Ambient Himmel↔Höhle + Licht), Fog, Vignette  -> Bildschirm
4. Overlay   Cursor, HP-Balken (Welt) · Namen, Sprechblasen, HUD (Bildschirm)
```

Die Tile-Info-Textur (192×192 Tiles um die Kamera, RGBA8) verbindet Welt und Shader:
**R** = wirft Schatten · **G** = gerade sichtbar · **B** = Höhlendach · **A** = schon erforscht.
Sie wird nur neu gebaut, wenn sich FOV oder Welt ändern oder die Kamera weit genug wandert.

Die Weltgenerierung ist bit-identisch zum Web-Prototyp in `web/` – ein Browser-Client und ein C++-Server
würden dieselbe Welt sehen.

## Nächste Schritte

- Echter Netzwerk-Transport (z. B. UDP mit ENet oder TCP/WebSocket) und ein eigenständiges Server-Binary auf Basis von `mm_game_logic`.
- Persistenz der Tile-Diffs pro Chunk, Sharding der Welt nach Regionen.
- Autotiling für Küsten/Übergänge, Dungeon-Ebenen, Items/Inventar, Normal-Maps, Wetter.
