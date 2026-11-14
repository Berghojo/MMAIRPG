# MMAIRPG – eigene Grafik-Engine für ein prozedurales Roguelike-MMO

Eine von Grund auf selbst geschriebene 2D-Engine in **TypeScript + rohem WebGL2** – ohne Engine- oder
Grafik-Bibliotheken und ohne ein einziges Bild-Asset. Alles, was man sieht, wird beim Start oder zur
Laufzeit prozedural erzeugt: Welt, Pixel-Art, Licht, Partikel, Namen.

| Tag | Nacht in einer Ruine | Höhle |
|---|---|---|
| ![Tag](docs/screenshots/day.png) | ![Nacht](docs/screenshots/ruin-night.png) | ![Höhle](docs/screenshots/cave.png) |

## Schnellstart

```bash
npm install
npm run dev        # http://localhost:5173/?seed=1337&name=Josh
npm test           # Unit-Tests (Vitest)
npm run build      # Typecheck + Produktions-Build nach dist/
```

`?seed=` akzeptiert Zahlen oder beliebigen Text – jeder Seed ist eine eigene, unendliche Welt.

**Steuerung:** WASD/Pfeile bewegen · in ein Monster laufen = angreifen · Leertaste/E graben bzw. Baum fällen ·
T Fackel setzen · Mausrad/+/- Zoom · L Licht an/aus · F Fog-of-War an/aus · N Zeitraffer · H Stats · Enter Chat

## Was die Engine kann

**Rendering (WebGL2)**
- **Instanziertes Chunk-Rendering:** jeder 32×32-Chunk ist *ein* statischer Instanz-Buffer (12 Byte pro Tile)
  und damit *ein* Draw Call. Neu gebaut wird nur, wenn sich die Version des Chunks ändert.
  Tile-Animationen (Wasser, Lava, Fackeln) laufen komplett im Vertex-Shader.
- **Kamera-relatives Rendering:** Positionen gehen relativ zu einem groben Render-Ursprung auf die GPU –
  dadurch bleibt die Float32-Präzision auch Millionen Tiles vom Ursprung entfernt exakt (wichtig für eine endlose Welt).
- **Pixelgenaue Darstellung:** ganzzahliger Zoom, Pixel-Snapping von Kamera und Sprites, gerade Canvas-Größen.
- **2D-Beleuchtung mit Schatten:** instanzierte Punktlichter (additiv, halbe Auflösung) mit Flackern.
  Schatten entstehen per Raymarching durch eine Tile-Okklusionstextur – Wände und Bäume werfen echte Schatten.
- **Tag/Nacht & Höhlen:** Umgebungslicht nach Tageszeit inkl. Dämmerung; ein „Dach“-Kanal pro Tile macht Höhlen
  dunkel und lässt am Höhleneingang weich Tageslicht hinein.
- **Fog-of-War:** sichtbar / erforscht / unbekannt, weich gefiltert, Erinnerung entsättigt und abgedunkelt.
- **Composite-Pass:** Szene × (Ambient + Licht) mit Over-Bright-Reserve, Vignette, Dithering gegen Banding.
- **Instanzierter Sprite-Batch** (bis 16k Sprites pro Draw Call, Spiegeln, Rotation, Blend-Modi),
  **Partikelsystem** (gepoolt), **Bitmap-Font** (Glyph-Atlas zur Laufzeit gerastert).
- **Prozeduraler Textur-Atlas:** ein `Painter`-API malt alle 16×16-Sprites (Terrain-Varianten, Animationsframes,
  Figuren mit zufälligen Paletten, Monster, UI) beim Start in einen 512×512-Atlas.

**Welt**
- **Deterministische Chunk-Generierung** aus `(seed, chunkX, chunkY)`: Simplex-Noise (fBm + Ridged) für Ozeane,
  Strände, Wiesen, Wälder und Gebirge mit Tunnelsystemen, Kavernen, Lava, Kristallen sowie zufällige Ruinen.
- **„Seed + Diffs“-Modell:** Spieleränderungen werden als sparse Diffs gespeichert und nach jeder (Neu-)Generierung
  angewendet. Chunks können jederzeit entladen werden – genau das Modell, mit dem ein MMO-Server Clients billig
  synchron hält (es wird nie die Welt übertragen, nur Seed und Änderungen).
- **Field of View** per Recursive Shadowcasting; Sichtblockade und Lichtschatten sind getrennt konfigurierbar.

**Netzwerk (MMO-Grundlage)**
- Protokoll (`ServerMessage`/`ClientMessage`) und `Connection`-Abstraktion – ein WebSocket-Transport kann die
  In-Process-Verbindung 1:1 ersetzen.
- **Snapshot-Interpolation** mit Uhrensync für fremde Entities, **Client-Prediction** für den eigenen Spieler.
- `LocalServer`: autoritative Server-Simulation im Browser (10-Hz-Snapshots, simulierte Latenz, Interest
  Management per AOI-Radius, Bots mit Chat, Monster-KI, Kampf, Respawn, Validierung von Bewegungen/Änderungen).

## Architektur

```
src/
  engine/                 # wiederverwendbar, kennt kein konkretes Spiel
    core/                 # math, rng (Hashing, sfc32), noise (Simplex), loop (Fixed-Step), input
    gfx/
      gl.ts shader.ts texture.ts      # dünne WebGL2-Schicht
      camera.ts                       # Zoom, Pixel-Snapping, Render-Ursprung
      atlas.ts color.ts               # prozeduraler Sprite-Atlas + Painter
      spriteBatch.ts font.ts particles.ts
      tilemapRenderer.ts              # Chunk-Meshes (instanziert), Autotiling, Tile-Lichter
      lightRenderer.ts                # Punktlichter + Schatten-Raymarching
      worldRenderer.ts                # Frame-Orchestrierung + Composite
    world/                # chunk, world (Seed+Diffs), tiles (Registry), fov
    net/                  # protocol, interpolation
    engine.ts             # Canvas, Kontext, Resize/DPR, Loop
  game/                   # konkretes Spiel auf Basis der Engine
    content/              # tiles, art (alle Sprites als Code), worldgen, names
    sim/localServer.ts    # Server-Simulation
    ui/hud.ts             # DOM-HUD, Chat, Minimap
    game.ts               # Client-Logik
tests/                    # Vitest: RNG/Noise, Weltgen-Determinismus, Diffs, FOV, Atlas, Netz
```

### Frame-Pipeline

```
1. Szene     Tilemap (1 Draw Call / Chunk) + Entities/Partikel  ──► RenderTarget (volle Auflösung)
2. Licht     alle Lichter instanziert, additiv, mit Schatten     ──► RenderTarget (halbe Auflösung)
3. Composite Szene × (Ambient(Himmel↔Höhle) + Licht), Fog-of-War, Vignette, Dither ──► Bildschirm
4. Overlay   Namensschilder, HP-Balken, Schadenszahlen, Sprechblasen
```

Die Tile-Info-Textur (192×192 Tiles um die Kamera, RGBA8) verbindet Welt und Shader:
**R** = wirft Schatten · **G** = gerade sichtbar · **B** = Höhlendach · **A** = schon erforscht.
Sie wird nur neu gebaut, wenn sich FOV oder Welt ändern oder die Kamera weit genug wandert.

## Nächste Schritte

- Echter Node-Server mit WebSocket, der `World`/`OverworldGenerator` direkt wiederverwendet (läuft bereits ohne DOM).
- Persistenz der Tile-Diffs (z. B. pro Chunk in einer Datenbank), Sharding der Welt nach Regionen.
- Autotiling für Küsten/Übergänge, Dungeon-Ebenen unter der Oberwelt, Items/Inventar.
- Normal-Maps für Sprites, Wetter (Regen/Nebel als Post-Effekt).
