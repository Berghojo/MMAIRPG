# MMAIRPG – realistisches Third-Person-Action-RPG mit eigener, optimierter C++-Engine

Eigene Engine in **C++20 + OpenGL 4.5** (Direct State Access, Compute Shader, Multi-Draw-Indirect).
Einzige externe Abhängigkeit ist **GLFW** (Fenster/Input); mitgeliefert sind miniaudio (Audiogerät) und
stb_truetype (liest die UI-Schriften). OpenGL-Loader, Renderer, Animation, Physik, Job-System, Profiler,
Schrift-Atlas, PNG-Encoder und Test-Framework sind selbst geschrieben.

**Oberflaeche:** Distanzfeld-Schrift (Cinzel fuer Titel und Namen, Barlow Semi Condensed fuer Beschriftungen und
Zahlen, OFL, `assets/fonts/`) in jeder Groesse mit Kontur und Schatten aus einem Atlas; schlichte flache Paneele, Leisten
mit Schadensspur, gemalte Faehigkeitssymbole mit Abklingkreis, Zielrahmen, Bossleiste mit Phasenmarke,
Gruppenrahmen, Instanz-Tracker und aufpoppende Kampfzahlen. Alles in einem Sprite-Batch (Text, Formen
und Symbole teilen wenige Draw Calls); die Groesse skaliert mit der Aufloesung (720p bis 4K).

| Wiese am Morgen | Wald |
|---|---|
| ![Wiese](docs/screenshots/meadow.jpg) | ![Wald](docs/screenshots/forest.jpg) |
| **Kampf am See** | **Goldene Stunde** |
| ![Kampf](docs/screenshots/combat.jpg) | ![Abend](docs/screenshots/dusk.jpg) |

> **Texturen werden offline gebacken.** `mm_texbake` erzeugt alle Materialien prozedural in hoher
> Auflösung (Standard 2048², `-DMM_TEX_ULTRA=ON` zusätzlich 4096²), baut Mip-Ketten und komprimiert sie nach BC7/BC5
> (`build/assets/textures/*.dds`). Das passiert automatisch beim Bauen; fehlen die Dateien, erzeugt der
> Client Platzhalter zur Laufzeit. Rezepte: `game/content/materials.cpp`. Optional ersetzen CC0-Fotoscans
> (ambientCG) die prozeduralen Ebenen: `tools/fetch_textures.py` bzw. `-DMM_FETCH_TEXTURES=ON`, siehe
> `assets/textures/README.md`. Der Client streamt die Mips unter einem VRAM-Budget pro Preset nach.

## Instanzen – der Kern des Spiels

Inspiriert von aktuellen MMOs mit Instanz-Fokus (Mythic+-Schlüssel, Duty-Support-Begleiter, Telegraph-Mechaniken):

- **Das Pumpwerk der Unterstadt als Instanz:** irgendwo 120–450 m vom Start (Wegmarke im HUD) steht ein
  Förderturm mit Messingkorb – der Lift (**E**) fährt hinab in ein vergrabenes Industrie-Labyrinth aus
  Ziegelgewölben, Rohrleitungen, Kesseln, Gitterrosten und Manometern. Das Gelände darüber wirft den
  Schatten; Licht kommt von Kohlebecken, Kesselfeuern und Käfiglampen. Hybrid-Aufbau: feste Lifthalle
  und Kesselhalle (Bossarena), dazwischen 3–4 per Seed erzeugte Kammern (Kesselhalle, Pumpenhalle mit
  Zahnrädern, Zisterne mit Laufsteg) und Gänge. Die Geometrie wird beim Laden zu wenigen Meshes
  zusammengefasst (kaum CPU-Kosten pro Frame); Licht- und Dampfquellen liegen als Liste im Layout.
- **5er-Gruppe mit Klassen** (freie Plätze mit Bots aufgefüllt, siehe *Klassen und Gruppe*): *Konstanze*
  (Bollwerk), *Salbei* (Feldscher), *Ventil* (Klinge), *Kimme* (Schütze). Alle weichen Boden-Telegraphen aus
  oder rollen hindurch; Gegner in der Unterstadt skalieren mit der Gruppengröße.
- **Schlüsselstein-Lauf:** Timer mit Todesstrafe, Feind-Prozent öffnet das Dampfschott zur Kesselhalle,
  Schlüsselstufe skaliert Leben/Schaden der Gegner, +1/+2 bei Abschluss in der Zeit, Lohnkiste mit Beute
  (erhöht den Schaden).
- **Gegner:** Rostläufer und Schrottkonstrukte (Automaten), Kanalratten (Rattenvolk) und Rohrbanden-Schläger
  ziehen als Meuten gemeinsam, Bedrohungstabelle, Leinen; Kesselkolosse mit Kegel-Schlag.
  Gegner laufen um Mauern, Gebaeude und steile Haenge herum (Blickfaecher), in der Unterstadt von Raum zu
  Raum durch die Durchgaenge. Wer sein Ziel nicht erreicht (Spieler hinter der Stadtmauer, auf einem Felsen)
  oder zu weit von zu Hause weggelockt wird, gibt auf: geheilt, ohne Bedrohung zurueck zum Ausgangspunkt
  und bleibt dort eine Weile ruhig (nur Treffer holen ihn zurueck). Nach der Leine laufen Meuten heim,
  statt mitten im Gang stehen zu bleiben.
- **Boss Agathe Kesselrauch, die Druckmeisterin:** Kegelhieb, Drucknova, Dampferuptionen unter allen
  Gruppenmitgliedern, ab 50 % Diener + Brühdampf-Ring (sicher nur nah an ihr). Telegraphen in Brührot,
  Glutorange und Messing sind nicht blockbar – der Ausweichsprint mit Unverwundbarkeit hilft.

## Bauen & Starten

Schritt-für-Schritt-Anleitung zum Testen (Spielen, Prüfskripte, Feature-Branches): [TESTEN.md](TESTEN.md).

Fertiger Spielordner unter Windows: `tools/package.ps1` baut `dist/Aetherhaven/Aetherhaven.exe` samt Daten.

Am einfachsten: `./start.sh` – wählt die GPU, baut bei Bedarf und startet das Spiel
(weitere Argumente gehen ans Spiel, z. B. `./start.sh --quality potato`; `./start.sh --help`).

Von Hand:

```bash
sudo apt install build-essential cmake libglfw3-dev     # GLFW wird sonst automatisch geladen
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/mmairpg --seed 1337
ctest --test-dir build --output-on-failure
```

Benötigt eine GPU mit **OpenGL 4.5** (Windows/Linux; macOS unterstützt nur 4.1). Getestet mit GCC 13 und
Clang unter Linux (warnungsfrei mit `-Wall -Wextra -Wpedantic -Wshadow`), MSVC ungetestet.

**Ruhiges Kampfbild:** Nur Titanen lassen die Kamera wackeln. Der eigene Held traegt einen hellen Rand, der auch durch Gegner und Waende zu sehen ist; in Haeusern bleibt
die Kamera auf Abstand und die Wand oeffnet sich rund um ihn. Hinter einem Titanen liegt eine Schneise aus Schutt, ueber die man einfach laufen kann.

**Steuerung (Action-Kamera):** Klick ins Spiel fängt die Maus, die Maus dreht die Kamera (Esc gibt sie frei) ·
Fadenkreuz in der Bildmitte · WASD laufen · Shift sprinten · **rechte Maustaste halten: Ziel aufschalten** (der Gegner
am nächsten zum Fadenkreuz; loslassen = freie Kamera) · Pfeiltasten links/rechts drehen · Mausrad Zoom (bis 30 m, im Titanenkampf bis 45 m) ·
**LMB (oder J) halten: Grundangriff** · **1–5 Klassenfähigkeiten** (gehen immer dorthin, wohin du zielst) · Leertaste springen, halten: Dampfschub (zündet auch im Sturzflug nach einem Luftabwurf); Angriffe, Fähigkeiten und Ausweichen gehen auch in der Luft ·
V Ausweichsprint (jeder Pfad hat seinen eigenen, ebenso seine Art zu fliegen) · Z (oder Y) Waffe ziehen/wegstecken · kein Blocken (Verteidigung: Ausweichsprint, Sprung, Bewegung) ·
P Gruppenfenster (F Bots auffüllen, X Bot entfernen) · E Lift/Lohnkiste · **M Bezirkskarte mit Ereignissen** (Linksklick Markierung setzen / Farbe wechseln, Rechtsklick entfernen) · N kleine Karte nordwaerts/mitdrehend · L Ton an/aus ·
+/- Lautstärke · F3 Profiler · F11 Vollbild · F1 HUD · F2 Qualitätsstufe · F4 Bildstil (A-F) ·
F5–F10 Schatten/SSAO/Bloom/FXAA/Gras/Vegetation an/aus · T Zeitraffer · **Esc Menü** ·
für Entwickler: Strg+B weckt den Titanen des Bezirks, Strg+Umschalt+B springt in die nächste Phase,
Strg+H ruft in der Testarena die nächste Horde (Esc, Entwickler, Testarena: ein leeres Feld für Kämpfe gegen Horden, Helden und jeden Titanen)

**Zielhilfe:** großzügig, aber nur am Fadenkreuz: ein Gegner zählt als anvisiert, wenn er höchstens 1 m + 10 % der
Entfernung neben der Ziellinie steht (nie mehr als 26° daneben, nie hinter dir). Dann biegen Schüsse, Würfe und Sprünge
auf ihn ein; sonst fliegen sie genau dorthin, wohin gezielt wurde. Heilwürfe suchen ebenso den angeschlagenen
Verbündeten am Fadenkreuz. Das Fadenkreuz wird rot, wenn die Zielhilfe greift.

**Menü (Esc):** Weiterspielen · Steuerung (alle Tasten) · Klasse wechseln (zum Testen: sofort, mit Aussehen, Waffe,
Fähigkeiten und Lebenspunkten; ein Bot dieser Klasse übernimmt deine alte) · Spiel beenden. Bedienung mit Maus
oder Pfeiltasten/W S + Enter; Esc geht zurück bzw. schließt. Solange es offen ist, ist der Mauszeiger frei und deine
Figur steht still; die Welt läuft weiter. Die Tastenliste kommt aus einer Tabelle (`game/ui/controls.cpp`), die auch
die Eingabe liest.

**Vollbild** (`--fullscreen` beim Start, F11 im Spiel schaltet hin und her): Hauptmonitor in Desktop-Aufloesung.
Randlos (unverziertes Fenster ueber den ganzen Monitor, unter WSL ueber X11/XWayland): ein exklusives Vollbild
verschwindet, sobald ein anderes Fenster nach vorn kommt, und WSLg laesst dabei den Windows-Rahmen stehen. Die Startausgabe
`Fenster: Plattform ..., Vollbild ..., Mausblick ...` und jede Umschaltung (`Vollbild an/aus: ...`) zeigen, was
benutzt wurde. Umgebungsvariablen zum Ausprobieren:
`MM_GLFW_PLATFORM=x11|wayland|auto` (auto: X11 unter WSL, sonst GLFW-Wahl; braucht GLFW >= 3.4),
`MM_FULLSCREEN=borderless|exclusive|auto` (auto: randlos),
`MM_MOUSE_LOOK=soft|lock` (Mausblick ohne/mit Zeigerfang; unter WSL standardmaessig soft).

**Qualitätsstufen** (`--quality potato|low|medium|high|ultra`, F2 im Spiel): Renderauflösung mit
Hochskalierung, Zahl/Größe der Schattenkaskaden, Vegetations-LOD und -Schatten (LOD1), Gras-Dichte,
SSAO/Bloom, Terrain-Detailebene, Texturauflösung. Gemessen auf einer integrierten AMD-Radeon-iGPU
(über WSL2/D3D12) in 1280×720, GPU-Zeit pro Frame:

| Stufe | Wiese | Wald (Kamera in den Kronen) | Kampf |
|---|---|---|---|
| potato | 11,3 ms | 16,6 ms | 12,5 ms |
| low | 16,1 ms | 23,8 ms | ≈17 ms |
| medium | 26,6 ms | 38,5 ms | ≈27 ms |
| high | 39,5 ms | 59,0 ms | 38,4 ms |

In der Instanz (potato): Eingangshalle 14,0 ms, Bosskampf 14,5 ms (mit geskinnten Figuren). Nachmessen: `MM_GPU=AMD tools/bench.sh`. `--tex-budget <MB>` überschreibt das Textur-VRAM-Budget,
`--assets <dir>` wählt andere gebackene Texturen. Unter WSL2 wählt `. tools/gpu-env.sh` die dedizierte GPU statt llvmpipe/iGPU.

**Headless/Benchmark:** `--screenshot out.png --frames N --size 1600x900 --teleport x,z --time 17.5
--camera yaw,pitch,abstand --profile --simulate combat|dungeon|boss --no-hud --gl-debug`
`--ui menu|steuerung|klassen|gruppe|held|farben|aussehen[,rasse,kopf]|entwicklung` zeigt Pausenmenue, Steuerung, Klassenwechsel oder Gruppenfenster (Screenshots der Oberflaeche).
`--showcase all|klassen|0..15` stellt alle Figurentypen (oder einen, als Portrait; mit `--camera 15,-2,0.5` das Gesicht) nebeneinander;
`klassen` zeigt die zehn Klassenfiguren mit gezogener Waffe (z. B. `--showcase klassen --bots 0 --teleport 282,200 --time 15 --camera 0,2,6.2`).
`--kunststil A|B|C|D|E|F` waehlt den Bildstil (`engine/render/art_style.*`, ein Datensatz fuer Tonemapping, Grading, Bloom,
Nebel, Himmel, Oberflaechen und Filter; im Spiel schaltet F4 weiter): A Grounded, B Stylized PBR (Filmic,
vereinfachte Materialien, Randlicht, Kantenabrieb), C Konzept (der Concept-Art-Look: Malfilter, Konturen, Messing-Grading,
warmer Rauchdunst; Stand und Plan: `docs/concept/POC.md`, frueher `--style konzept`), D Stylized Atmospheric (Materialien
von B in der Luft von C, Lichtstrahlen, ohne Filter), E Cyberpunk Overdrive (Neonlicht), F Aetherhaven (Standard: goldenes
Abendlicht, violette Schatten, leichter Malfilter und Konturen wie in den Konzeptbildern). `--studio` bleibt immer bei A.

## Engine-Architektur und Optimierungen

**GPU-getrieben, wenig CPU-Arbeit pro Frame**
- **Vegetation:** Platzierung pro 64-m-Zelle parallel auf dem Job-System; ein Compute-Shader cullt
  *alle* Instanzen gegen Kamera **und** alle 4 Schattenkaskaden in einem Dispatch, wählt das LOD und
  schreibt kompakte Listen + Indirect-Commands → **ein `glMultiDrawElementsIndirect` pro Ansicht**.
- **Gras:** komplett auf der GPU erzeugt (Compute: Höhe, Hang, Waldanteil, Frustum-Culling) mit
  2 LOD-Stufen (nah 7 Halme × 5 Segmente, fern 3 Halme × 2 Segmente), Halme per Vertex Pulling
  ohne Mesh-Speicher.
- **Figuren:** jede Figur ist ein kompakter `Appearance`-Datensatz (Spezies Mensch/Automat/Rattenvolk,
  ~40 Regler für Körper und Gesicht, Stil-Slots für Haare, Bart, Kleidung, Kopfbedeckung, Waffen,
  Farbpaletten, Dampf-Prothesen; als Hex-String speicherbar). Daraus werden Signed-Distance-Formen
  modelliert (Anatomie, Gesicht, Fell/Schnurrhaare/Schwanz, Automaten-Chassis mit Feuerrost,
  geschichtete Kleidung, Prothesen), jede Schicht parallel mit Surface Nets polygonisiert, per
  Quadric-Error-Metrik auf 3 LODs vereinfacht (≈0,5 / 2,5 / 8 mm Abweichung), verdeckte Innenflächen
  entfernt, AO und Hautgewichte gebacken (≈3 s für alle Typen parallel, deterministisch). GPU-Skinning
  (4 Einflüsse, Knochenpalette im SSBO); alle Figuren in einem Multi-Draw-Indirect pro Pass.
- **Menschen** nutzen das MakeHuman-Basismodell (CC0, `assets/human/`): die Regler steuern dessen
  Morph-Targets (Geschlecht, Alter, Gewicht, Muskeln, ~45 Gesichts-/Körpermerkmale), das Skelett wird
  pro Figur an den Körper angepasst (Beine auf die IK-Längen). Kleidung, Haare und Bärte legen sich als
  Distanzfeld um die Haut (6-mm-Gitter mit nächstem Hautdreieck, daraus auch ihre Hautgewichte).
  Die Haut trägt fotobasierte Detailtexturen (tonneutral, der Hautton kommt aus der Palette) mit
  Augenbrauen in Haarfarbe und Lippenstift-Maske; Wimpern sind ausgeschnittene Karten.
  Haare und Bärte sind feste Flächen: Kopfhaut plus Strähnen-Kegel entlang der Kämmrichtung, schattiert mit
  einer gebackenen Strähnentextur (Albedo, Normalen, Tiefe) in Fluss-UVs vom Wirbel, Scheitel oder Kinn aus,
  mit verschobenen Glanzbändern entlang der Strähnen; Haaransatz und rasierte Partien liegen als weicher
  Schatten auf der Haut.
  12 Frisuren (u. a. Pferdeschwanz, Undercut, Seitenscheitel, Locken) und 7 Bartformen (Stoppeln als
  Hautschatten), alle in jeder Haarfarbe der Palette (natürliche Töne und Färbungen).
  Neu erzeugen: `tools/import_makehuman.py` (Morph-Targets) und `tools/bake_human_skin.py` +
  `mm_texbake --rgba` (Hauttexturen), siehe Kopf der Skripte.
- **Ruestung und Stoff mit Volumen:** Oberteile werden ueber den Rumpf drapiert (konvexer Loft je Hoehenring:
  Stoff spannt ueber Brust und Ruecken, faellt begrenzt ab, Mantel- und Robensaeume schwingen aus). Plattenteile
  (Brustplatte mit Bauchreifen und Manometer, Halsberge, Bauchreifen und Beintaschen, Armschienen, Beinschienen
  mit Kniekachel) sind Schalen mit 8 mm Dicke, stehen 1-2 cm vom Darunterliegenden ab, sind starr an einen
  Knochen gebunden und tragen Messingraender und Nieten; eine unsichtbare Fuellung verdeckt Stoff und Haut
  darunter. Guertel liegen auf dem drapierten Stoff, mit Schnalle und Taschen.
- **Klassenfiguren** nach der Konzeptzeichnung `docs/concept/classes_all.png` (Gruppenplatz-Aussehen 0-3):
  *Schuetze* (Schlapphut mit Brille, rotes Halstuch vor dem Gesicht, Staubmantel mit Patronengurt, Druckkessel
  mit Schlauch, Dampfgewehr mit Zielfernrohr), *Bollwerk* (Kesselhelm mit leuchtendem Sehschlitz, Plattenrock mit
  Signalhorn, Schulterplatten, Turmschild mit Sehschlitz und Zahnrad, Saebel), *Feldscherin* (heller Feldmantel,
  Rotkreuz-Armbinde, rote Schaerpe, Messing-Sanitaetskasten, Brille im Haar, Laternenstab), *Klinge*
  (Lederharnisch, genietete Schulter- und Armplatten, rotes Halstuch und Schaerpe, zwei Hackmesser mit
  Loechern). Gegner behalten ihr Aussehen.
- **Zivilisten** (docs/ZIVILKLEIDUNG.md): das Stadtvolk wird aus geteilten Koerpern, Koepfen, Frisuren, Baerten und
  Kleidungsteilen zusammengesetzt und kleidet sich je nach Bezirk, Beruf, Nacht und Weltlage; Wachen bleiben
  gepanzert. Zum Ansehen: `--lage <normal|awakening|encounter|aftermath|reconstruction|restored>`,
  `--studio --showcase zivil --bezirk <karte> [--zivil <ab>,<zahl>|benannt]` und
  `--showcase 15 --look elf-m/face_elf_m_b/hair_e_half_up/beard_c_braided` (auch `auto_*`, `haarfarbe=N`,
  `bartfarbe=N`, `haut=N`).
- **Prothesen** (Arme: Uhrwerk/Kolben/Dampfhammer, Beine: Federbein/Hydraulik, Augen: Monokel/Okulare,
  Kiefer: Atemmaske/Eisenkiefer, Druckwirbelsäule, Kesselherz) verändern Aussehen *und* Werte
  (`augmentStats`: Schaden, Tempo, Rüstung, Sicht …) und belasten die Dampfdruck-Kapazität.
- **Terrain:** CDLOD-Quadtree (Strugar) – ein 33×33-Gitter instanziert, Geomorphing ohne Risse,
  Höhen/Normalen im Vertex-Shader → ein Draw Call für den ganzen Boden, kein Höhendaten-Streaming.
- Gemessen (Software-Rasterizer im Container): **CPU-Anteil des Renderers ≈ 0,05 ms/Frame**,
  ~35–40 Draw Calls für die gesamte Szene inkl. 4 Schattenkaskaden.

**Texturen:** offline gebacken (`tools/texbake`): Albedo+Rauheit/Deckkraft als **BC7** (sRGB),
Normalen-XY und AO+Höhe als **BC5** – 3 statt 8 Byte/Texel, beides Kern-GL ≥ 4.2, also auch auf alten
iGPUs. Mips linear gefiltert, Rauheit wächst mit der weggefilterten Normalenvarianz (Toksvig, kein
Glitzern in der Ferne), Alpha-Abdeckung von Laub bleibt über alle Mips erhalten, AO aus der Höhenkarte.

**Speicher & Synchronisation:** persistent gemappter, fence-geschützter Ring-Buffer (3 Frames) für
Uniforms/Instanzen; ein gemeinsamer std140-Frame-UBO für alle Shader; Immutable Storage (DSA).

**Bildqualität**
- PBR (GGX/Smith/Schlick), Sky-IBL aus der Atmosphären-LUT, Split-Sum-Approximation.
- Physikalische Atmosphäre (Rayleigh + Mie) als 128×64-LUT, nur bei Sonnenbewegung neu berechnet;
  Sonnenfarbe auf der CPU aus demselben Modell; Wolken, Sterne, Mondlicht.
- **Reverse-Z** mit unendlicher Far-Plane (`glClipControl`, Float-Depth) für große Sichtweiten.
- 4 kaskadierte Schatten (2048², Texel-Snapping, Depth-Clamp, gedrehtes Poisson-PCF);
  **gestaffelte Updates** (Kaskaden 0–1 jeden Frame, 2 jeden zweiten, 3 jeden vierten).
- MRT-Hauptpass (direktes / Umgebungslicht getrennt) → **SSAO ohne Z-Prepass** korrekt nur auf
  Umgebungslicht; halbe Auflösung + tiefenbewusster Blur.
- Höhennebel mit Mie-Streuung (Aerial Perspective), Wasser mit Refraktion/Absorption/Fresnel/Schaum,
  Soft-Particles, **Auto-Belichtung vollständig auf der GPU**, Bloom, ACES-Tonemapping, FXAA.
- Alpha-Kantenschärfung gegen ausdünnendes Laub, Cotangent-Frame-Normalmapping ohne Tangenten,
  gerastertes Ausblenden von Zweigen vor der Kamera.
- **Gaslicht:** geclusterte Punktlichter komplett auf der GPU (Compute: Frustum-Culling mit
  Flackern, 16×9×Z-Cluster mit logarithmischer Tiefe für Reverse-Z), GGX + gefensterter
  1/d²-Abfall in Gelände, Vegetation, Wasser und Figuren; Laternen gehen in der Dämmerung an.
- **Lampendunst:** Froxel-Volumen (analytisch integrierte Streuung je Scheibe, geschachtelt in die
  Cluster), pro Pixel gejittert; rußig getönter Nebel und dunklere Belichtung bei Nacht.
- **Dampfschwaden** als GPU-Partikel (Compute-Pool, deterministischer Respawn, Curl-Drift,
  einmal pro Partikel beleuchtet: Schatten, Himmel, Punktlichter), sortierfrei per Weighted-Blended-OIT,
  auf niedrigen Stufen in halber Auflösung.
- **Nässe** (`Environment::wetness`): dunklere, glattere Oberflächen und Pfützen auf flachem Boden.
- Testen: `--lights-demo [anzahl]` (Straßenlaternen + Dampfschächte um den Spawn, z. B. mit
  `--time 22`); Feuerschalen im Dungeon sind echte Punktlichter.

**Profiling:** GPU-Timer pro Pass (Queries mit 4 Frames Latenz, kein Stall) + CPU-Sektionen → F3.

**Animation & Gameplay**
- Skelett mit Vorwärtskinematik, prozedurale Lauf-/Rennzyklen mit **Fuß-IK auf dem echten Gelände**,
  3er-Schwertcombo im Laufen (weiches Zielen), Sprung (Bogen mit Schwerkraft, Fallen von Kanten),
  Waffe im Kampf gezogen, sonst im Holster (Hüfte/Rücken), Federn für Gewichtsverlagerung, Landung und Treffer-Stopp, Ausweichsprint mit Unverwundbarkeit, Treffer- und Todesanimation.
- **Lebendige Bewegung** (`game/sim/anim_layers.*`, `character.cpp`): Armschwung mit Gegenrotation von
  Huefte und Schultern, Auf und Ab, Lage in Kurven und beim Beschleunigen/Bremsen (federt nach), Gehen und
  Rennen deutlich verschieden (Flugphase, Ferse hoch). Schritte: Abrollen ueber die Zehen, Schrittlaenge und
  Takt haengen an der echten Geschwindigkeit (`actorStepLength`, gemeinsam mit der Simulation: kein Rutschen
  bis 8,2 m/s). Angriffe mit Ausholen, schnellem Schlag, Nachschwung und Rumpfdrehung; im Stand ein Schritt in
  den Schlag, im Lauf laufen die Beine weiter. **Ausweichsprint** als gerichteter Satz (vorwaerts Ausfallschritt,
  rueckwaerts Huepfer mit Deckung, seitlich Abstoss mit dem hinteren Bein; Diagonalen mischen), tiefer Schwerpunkt,
  Abstoss bei `DODGE_PUSH_OFF` (Marke fuer Dampfstoss-Effekte), gefedert in Lauf, Angriff oder den naechsten Satz.
- **Leerlauf**: Atmen, Gewichtsverlagerung, Umschauen; nach 3-6 s gelegentlich Strecken, Waffe pruefen,
  Nacken knacken, Ausruestung richten, Fuesse umsetzen (deterministisch je Figur, nie zweimal dasselbe);
  gezogene Waffe = Kampfstellung (breiter, tiefer). **Spezies**: Automaten steif mit Servozittern und
  Dampfzucken, Rattenvolk geduckt und zappelig (Schnuppern, Ohrzucken). Dieselbe Ebene fuer die Stadtbewohner.
- **Waffenprofile** (Tabelle in `anim_layers.cpp`, eine Zeile je Waffe bzw. Nebenhand): Gewicht, ein-/beidhaendig,
  Holster, Bereitschaftshaltung, Griff am Holster. Ziehen/Wegstecken: greifen, ziehen im Bogen, einpendeln,
  nur Oberkoerper, jederzeit unterbrechbar; die Hand ist beim Sockelwechsel am Griff (Testwerkzeug
  `MM_TUNE_GRAB=1` passt die Griffposen an). Schwere Waffen (Dampfhammer): langsames grosses Ausholen,
  Schwerpunkt tiefer, breiter Stand, Nachziehen, Hubbewegung beim Ziehen, langsamerer Schritt. Nebenhand:
  Turmschild (Bollwerk) bzw. Schutzschild vorn und oben auch beim Schlagen (Saebel tief, Ladung schwer), zweites
  Hackmesser schlaegt im Wechsel, Laternenstab aufrecht in einer Hand (Anlehnen im Stand), Dampfgewehr schraeg auf
  dem Ruecken, gezogen in der rechten Hand; die Stuetzhand greift nur beim Zielen den Vorderschaft.
- **Klassen-Angriffe** (`upperTarget`, Schlag nach Stil + Schritt statt nach Action; Dauer aus
  `attackStepDuration`, Treffer der Animation (`animStrikeTime`) immer mitten im aktiven Fenster): Bollwerk Hiebe
  um bzw. ueber die Schildkante, Schildstoss mit Schulter und Ausfallschritt (der Ansturm beginnt im Ausholen);
  Feldscher flaches Fegen mit dem Stab, dann Stoss mit dem Laternenende; Klinge Hackmesser links/rechts/links, dann
  Kreuzhieb (ueber dem Kopf gekreuzt, nach aussen und unten auseinander); Schuetze Gewehr an der Schulter (Wange am
  Schaft, Nebenhand am Vorderschaft, auch im Laufen), Rueckstoss je Schuss, beim Dampfablassen Gewehr gesenkt und
  gekippt, die freie Hand faechelt. Die Gewehrhaltung haengt vorerst am Angriffsstil, nicht an der Waffe.
- Simulation ohne GPU (testbar): Hanglimit, Wasser, Kollision mit Bäumen/Felsen, Energie (nur fuer Ausweichsprints), Klassenfähigkeiten, Bedrohung,
  Treffer-Zonen, Gegner-KI (Patrouille, Verfolgen, Umkreisen, Angriffe mit Cooldown), Respawns.

## Figuren-LOD (Dreiecksbudget, Bildhoehe, Proxy)

Jede Figur hat drei Stufen (`CharacterLodPolicy`, characters.hpp). Die **Nahstufe** traegt die Modelle so fein, wie sie
modelliert sind; ihre Grenze von 420000 Dreiecken samt Waffen faengt nur Ausreisser ab. LOD1 (24000) und der Proxy (2700)
haben ein festes **Dreiecksbudget**; ein Teil davon geht an die Waffen (Ladestufen je Teil nach Anteil, kleine Teile wie
Nadeln und Zahnraeder fallen in der Ferne weg, die Silhouette bleibt). Wird das Budget ueberschritten, vereinfacht der Bau
fehlerbegrenzt (hoechstens 2 bzw. 8 mm Abweichung, kleine Einzelteile wie Knoepfe und Nieten gehen zuerst). Der **Proxy**
ist eine geschlossene Huelle aller Schichten (Maentel als Volumen), grob polygonisiert und auf das Budget vereinfacht;
Farben und Hautgewichte uebernimmt er von LOD1.
Die Stufe waehlt die **Bildhoehe** der Figur in Pixeln (Sichtfeld und Aufloesung, nicht nur der Abstand), mit
Hysterese gegen Flackern: LOD0 ab 320 px, LOD1 ab 55 px, darunter Proxy (`--figuren-lod 320,55`,
`--figuren-budget 420000,24000,2700`). Schatten wirft jede Figur eine Stufe groeber, bewegliche Dampfteile nur in LOD0;
Spieler, Gruppe, Gegner und alle Stadtbewohner nutzen dasselbe System und dieselben instanzierten Multi-Draws.
`--profile` / F3 zeigt sichtbare Figuren je Stufe, Dreiecke, Bildhoehe der naechsten Figur, Meshes im Multi-Draw
(Kamera und Schatten) und die Groesse des Mesh-Pools. Vergleich LOD0 / LOD1 / Proxy aus der Naehe: `docs/screenshots/character_lods.jpg`.

## Klassen und Gruppe

![Acht Klassenfiguren](docs/screenshots/classes.jpg)

**Zehn Klassenfiguren** (Konzept: `docs/concept/classes_lineup_ingame.png`): jede Klasse gibt es als Mann und als Frau,
mit derselben Waffe und Klassenidentitaet, aber eigener Silhouette. Die Maenner sind breit und schwer gepanzert
(langer Staubmantel, Vollplatte mit Kesselhelm, langer Feldschermantel mit Messing-Schulterplatten, Lederkuerass mit
Schulterplatten), die Frauen tragen enger geschnittene, offenere Ruestung: kurzer offener Mantel bzw. Panzer- oder
Ledermieder mit freier Taille (`TV_BARE_MIDRIFF`), freie Arme (`TV_SLEEVELESS`) und eine einzelne grosse
Schulterplatte (`SV_ASYMMETRIC`). Bollwerk: Dampfhammer und Turmschild (der Schildarm haelt den Schild, der Hammer
wird einhaendig gefuehrt). Alle Dampfwaffen tragen blau leuchtende Energiekammern (Gewehr ueber dem Lauf, Hammer im
Stiel, Stab unter der Laterne, Zellen in den Hackmessern, Kern im Zahnrad des Schildes) und bewegliche Teile:
Rueckstossdaempfer am Gewehr, Druckzylinder am Hammer, kreisende Messingringe um die Laterne, das Schildzahnrad.
Das Geschlecht waehlt `--geschlecht m|w` (Standard: Schuetze, Bollwerk und Ronin m, Feldscher und Klinge w) oder im Spiel
Esc > Klasse wechseln > "FIGUR: MAENNLICH/WEIBLICH"; die Bots der Gruppe sind gemischt.

Tanken und Heilen kommen aus **Klassenfähigkeiten** (kein Blocken: Verteidigung ist Ausweichen, Sprung und Bewegung).
Jede Klasse hat **fünf Fähigkeiten** auf **1–5**, und jede bewegt die Figur wirklich: Position und Kollisionskörper
legen den Weg zurück, nicht nur das Modell. Fähigkeiten kosten
nichts und sind allein durch ihre **Abklingzeit** begrenzt: kurz bei den kleinen, lang bei den großen.
Jede Fähigkeit läuft durch vier Phasen (Ausholen, Bewegung, Wirkung, Erholung); Ausweichen bricht sie jederzeit ab
(vor der Wirkung wird sie erstattet), nach dem Freigabezeitpunkt läuft die Figur sofort weiter oder kettet die nächste an. Die Leiste zeigt
Symbol, Taste und die Restzeit als Blende; eine zu frühe Taste blinkt rot, eine bereite Fähigkeit blinkt
hell. Symbole: gemalte Szenen aus
den Modellen des Spiels (`assets/abilities/icons.png`, gemalt von `tools/blender/icons/ability_icons.py`; Ansicht:
`build-check/mm_icons --flat --out symbole.png`).

**Ausweichen (V)** ist ein kurzer Sprint von ~4 m in 0,28 s in Laufrichtung, ohne Eingabe nach hinten. Die Figur
dreht sich dabei nicht (seitlich und rueckwaerts ausweichen, nur im Sprint ohne Ziel nach vorn); der Stoss (0,2 s)
ist unverwundbar, in der kurzen Erholung greift die Laufeingabe schon wieder, ein gehaltener Angriff startet und der
naechste Sprint ist moeglich. Ausweichen bricht Schlaege, Faehigkeiten (auch im Sprung), Trefferreaktionen und
Rueckstoss ab; Tasten werden nicht vorgemerkt. `CharacterState::dodgeDir` gibt der Animation die Richtung
im lokalen Rahmen.

**Energie** (Leiste unter dem Leben, "ENERGIE n" = Ausweichsprints verfuegbar) braucht nur das Ausweichen: 30 je
Sprint von 100, also drei am Stueck; 1 s nach dem letzten laedt sie mit 20/s nach (leer bis voll in 6 s). Angriffe,
Combos, Sprung und Sprint kosten nichts und werden bei leerer Energie nie blockiert. Die Gruppe laeuft 5,3 m/s und
sprintet 8,2 m/s, beschleunigt in ~0,2 s und bremst in ~0,17 s; Faehigkeiten ohne eigenen Sprung behalten im Laufen das
volle Tempo (nur Ansturm/Hakensprung/Rueckstoss, Ausweichen, Treffer, Tod und Sprungbogen uebernehmen die Bewegung),
Nahkampfschlaege bremsen beim Ausholen und Treffen.

**Grundangriffe** (LMB, `classes.cpp` `makeAttacks`): jede Klasse hat ihre eigene Waffe statt der gemeinsamen
3er-Schwertcombo. Gehaltener (oder in der zweiten Haelfte der Erholung gedrueckter) Angriff kettet den naechsten
Schritt, ohne die Erholung abzuwarten; im Nahkampf bremst Ausholen und Treffen die Laufgeschwindigkeit auf 60 %. Gegner,
Wachen und Figuren ohne Klasse behalten das Schwert (`AttackStyle::Sword`). Jeder Schlag ist eine Figur des ganzen Koerpers (Ausholen, kurzes Halten, Hieb in
wenigen Bildern, Nachschwung) und traegt den Nahkaempfer ein Stueck nach vorn; beim eigenen Helden dehnen sich Arm und Koerper dabei fuer
wenige Bilder. Jeder der sechs Pfade einer Klasse hat eine eigene Form mit eigener Wirkung, siehe [docs/FAEHIGKEITEN.md](docs/FAEHIGKEITEN.md).
Die Tabelle zeigt die schlichte Form ohne Pfad.

| Klasse | Waffe | Schritte (Ausholen/Treffer/Erholung in s) | Schaden | Besonderes | Zyklus-DPS* |
|---|---|---|---|---|---|
| Bollwerk | Saebel + Turmschild | Hieb 0,22/0,12/0,30 · Hieb 0,20/0,12/0,32 · Schildstoss 0,26/0,10/0,42 | 13 · 13 · 10 | Stoss: 1,6 m Rueckstoss, Taumeln, 2,5× Bedrohung (Hiebe 1,5×) | ~14 |
| Feldscher | Laternenstab | Fegen 0,22/0,14/0,30 · Stoss 0,20/0,10/0,36 | 12 · 14 | Reichweite 2,9/3,2 m; **Funkenglut**: jeder Treffer heilt den schwaechsten Verbuendeten (14 m) um 4/6 | ~12 + ~7,6 Heilung/s |
| Klinge | zwei Hackmesser | links/rechts/links je 0,10/0,08/0,14 · Kreuzhieb 0,16/0,12/0,28 | 8 · 8 · 8 · 20 | schnellste Kette, Finale breiter (2,2 m) | ~33 |
| Ronin | Grosskatana | Bogen 0,22/0,12/0,24 · Bogen 0,22/0,12/0,26 · weiter Bogen 0,34/0,13/0,36 | 17 · 17 · 30 | beidhaendig, langsam; jeder Hieb wirft eine Klingenwelle 13 m weit (80 % Schaden, durchschlagend) | ~35 |
| Schuetze | Dampfbuechse | Schuss 0,08/0,04/0,30 (alle 0,42 s) | 11 | Kugel 24 m zum Fadenkreuz (Zielhilfe), auch im Laufen; nach 6 Schuessen 0,9 s Dampf ablassen | ~21 |

\* mit Klassenfaktoren, Treffer jedes Schritts angenommen, ohne das fruehe Ketten (das bringt im Nahkampf rund 30 % mehr).
Kein Halten-Schild beim Bollwerk. Fuer die Animation: `CharacterState::attackStyle`/`attackStep` (Klinge Schritt 3 = Attack3, Schuetze
Schritt 1 = Ablassen in Attack2), Dauer `attackStepDuration(style, step)`.

**Klassenwerte** (`makeClasses`, links in der Leiste am unteren Rand; gruen = durch einen Buff erhoeht, rot = gesenkt):

| Klasse | Ruestung | Krit-Chance | Krit-Schaden | Heilkraft |
|---|---|---|---|---|
| Bollwerk | 30 | 5 % | 150 % | 100 % |
| Feldscher | 12 | 5 % | 150 % | 115 % |
| Klinge | 15 | 20 % | 175 % | 100 % |
| Schuetze | 10 | 15 % | 200 % | 100 % |
| Ronin | 20 | 12 % | 185 % | 100 % |

Ruestung mindert Treffer auf 100 / (100 + Ruestung). Heilkraft staerkt gewirkte Heilung und Schilde. Ausruestung bleibt reines Aussehen;
die Knoten der Faehigkeitennetze heben diese Werte, Angriff, Tempo, Abklingen und Heilung/s dauerhaft ([docs/FAEHIGKEITEN.md](docs/FAEHIGKEITEN.md)).

Die Fähigkeiten im Einzelnen (Storyboards: `docs/concept/faehigkeiten_*.png`, Regeln: [docs/class_concepts.md](docs/class_concepts.md)):

| Klasse | Fähigkeit | Wirkung | Abklingzeit |
|---|---|---|---|
| Bollwerk | 1 Kolbenschlag | Ausfall 2 m, schwerer Hammerschlag: 38 Schaden in 3 m, verspottet, +1 Druck | 4,5 s |
| Bollwerk | 2 Eiserne Bastion | Taste halten hebt bis zu 4,5 s im Gehen den Schild (55 % Schutz) und speichert den abgewehrten Schaden (hoechstens 60), Loslassen entlaedt ihn als Druckwelle in 4,5 m, 30 Schild, +1 Druck (+2 mit Abwehr) | 12 s |
| Bollwerk | 3 Dampfansturm | Ansturm 7 m: rammt alles im Weg und wirft es 3 m weit, wer dabei aufprallt nimmt 12 Schaden, +1 Druck | 10 s |
| Bollwerk | 4 Bebenhammer | Sprung 4 m: 42 im Umkreis 4,5 m, betaeubt 1,5 s, bremst 3 s, +1 Druck | 14 s |
| Bollwerk | 5 Festungsprotokoll | 2 m vor: Aura 7 m fuer 8 s mit 30 % Schutz, 40 Schild fuer alle, 24 Schaden, verbraucht den Druck | 30 s |
| Feldscher | 1 Laternenpuls | 1 m vor: heilt 22 im Umkreis 9 m, blendet Gegner | 2 s |
| Feldscher | 2 Aetherinfusion | Seitschritt 1,5 m: Ziel +50, dann 7 je s fuer 5 s | 8 s |
| Feldscher | 3 Genesungsbake | 2 m vor: Laterne heilt 9 je s im Umkreis 7 m, 10 s | 20 s |
| Feldscher | 4 Notfallbarriere | 2,5 m zurueck: 45 Schild, 35 % Schutz im Umkreis 5 m | 15 s |
| Feldscher | 5 Lebenslinie | 4 m im Gehen: 5 x 20 im Umkreis 12 m, holt Gefallene | 90 s |
| Klinge | 1 Zwillingsbogen | Diagonal 2 m: zwei Schnitte mit je 15 Schaden und je 1 Kerbe, Blutung 3 s | 3 s |
| Klinge | 2 Schattenschritt | Sprung durch die Schatten hinter das Ziel: 18 Schaden, 1 Kerbe, bremst 40 % | 8 s |
| Klinge | 3 Wirbelsturm | 1,2 s Wirbel im freien Lauf: fuenf Treffer rundum mit je 8 Schaden (der letzte 12) und je 1 Kerbe | 10 s |
| Klinge | 4 Phantomwacht | Ausweichschritt, dann 0,85 s Parade im Gehen: haelt einen Angriff ganz auf, der Held erscheint hinter dem Angreifer (bis 14 m) und schlaegt mit 44 Schaden, 0,8 s Betaeubung und 2 Kerben zu | 8 s |
| Klinge | 5 Finsternistanz | Unverwundbar acht Spruenge von Gegner zu Gegner (10 m weit) mit je 9 Schaden, das Finale erntet alle Kerben; stark unter 35 % Leben | 24 s |
| Schuetze | 1 Aetherpuls | Halten laedt 1,1 s lang auf: 24 bis 72 Schaden, 30 m, das Geschoss waechst und stoppt beim ersten Gegner | 2,5 s |
| Schuetze | 2 Springmine | wird nach 0,6 s scharf und geht unter dem ersten Gegner hoch: 48 Schaden, 3,5 m; 3 Aufladungen | 8 s je Mine |
| Schuetze | 3 Donnerbuechse | Schrotkegel 9 m: 72 Schaden aus der Naehe, 14 am Rand; der Rueckstoss wirft den Schuetzen 4 m zurueck | 7 s |
| Schuetze | 4 Enterhaken | zieht bis 22 m weit zu Gegnern, an Waende und auf Daecher; 22 Schaden bei der Ankunft | 9 s |
| Schuetze | 5 Luftschlag | Leuchtrakete aufs Ziel (28 m), dann zwoelf Bomben in einer Reihe zu je 38, 3,4 m | 60 s |
| Ronin | 1 Sichelschlag | Taste halten laedt im Gehen bis 1,5 s auf, Loslassen schickt nach 3 m Vorstoss die Klinge los: 20 bis 50 Schaden, bis 2,2-fache Groesse, 15 bis 19,5 m weit, +1 Atem | 8 s |
| Ronin | 2 Susanoo | Riesige Geisterruestung fuer 6 s: 45 Schild, 30 % schneller, Ausweichen laedt 150 % schneller; im Laufen wirkbar, +1 Atem | 14 s |
| Ronin | 3 Eisenruhe | 2 s Paradehaltung im Gehen: pariert einen Angriff vollstaendig, die Druckwelle trifft alle in 5,5 m (28 Schaden), danach endet die Haltung, +1 Atem (+2 mit Parade) | 12 s |
| Ronin | 4 Wolkenpfad | Sturmschnitt ueber 8 m durch Gegner hindurch: 24 Schaden an allen im Weg, +1 Atem | 8 s |
| Ronin | 5 Himmelsiegel | Sprung in die Luft, zehn Hiebe zu 5 und ein Schlusshieb zu 15, jeder schickt eine Welle 14 m weit, nutzt Atem | 24 s |

**Wege des Schuetzen:** Kein Rang ersetzt etwas, alle drei Wege lassen sich mischen. Elektrizitaet bestimmt, was mit dem getroffenen Gegner geschieht
(Blitze springen weiter, laehmen, ziehen zusammen), Schwarzpulver, was am Ort geschieht (Explosion, Gegner ineinander schleudern), Technologie, wer mitmacht
(Drohnen, krabbelnde Minen, der Golem). Bosse werden nicht gezogen oder geschleudert, sie nehmen den Schaden sofort.
**Druck des Bollwerks:** Jede vollendete Faehigkeit 1 bis 4 gibt einen Punkt, eine Abwehr in der Bastion einen weiteren (hoechstens drei). Das
Festungsprotokoll verbraucht alle Punkte, jeder staerkt Schild und Schaden um 25 %. Drei Felder in der Leiste zeigen den Vorrat.

**Aufprall:** Wen das Bollwerk gegen eine Wand oder einen anderen Gegner wirft, der nimmt Aufprallschaden und ist 0,7 s betaeubt, der Getroffene ebenso.

**Pfade des Bollwerks:** *Seismisch*: Beben, Bodenwellen, Wucht und Aufprall. *Hitze*: Feuer, aufgeweichte Panzer, Lava und Ausbrueche. *Heilig*:
Segen, Schilde, ein Wall aus Licht und Schaden, den er fuer andere traegt.

**Elementpfade des Bollwerks:** *Blitz*: Man laedt Gegner auf und waehlt dabei, welche zwei; sind beide in Reichweite, krachen sie zusammen. *Wasser*: Ein Strom verbindet Gegner, jeder Treffer auf einen trifft auch die anderen,
und am Ende bricht ein Sog. *Natur*: Dornen wachsen am Helden (hoechstens 10, auch mit erhobenem Schild) und stechen jeden Angreifer; man stellt sich absichtlich in den Ansturm oder spart sie fuer den grossen Ausbruch.
Ansehen mit `--entwicklung 0/0/0/3/0/0` (Blitz), `0/0/0/0/3/0` (Wasser), `0/0/0/0/0/3` (Natur).

| Seismisch | Rang I | Rang II | Rang III |
|---|---|---|---|
| Kolbenschlag | wirft weiter, mit Aufprall | Bodenwelle 8 m nach vorn | halten laedt den Hammer auf |
| Eiserne Bastion | jeder abgewehrte Schlag laesst den Boden beben, schneller mit Schild | Druckwelle wirft weit, mit Aufprall | Nachbeben betaeubt |
| Dampfansturm | jeder zweite Meter bebt | der Boden schiebt sich am Ziel 7 m weit auf | Aufprall reisst Umstehende mit und verkuerzt die Abklingzeit |
| Bebenhammer | weiter, groesser, unverwundbar im Flug | Beben wirft mit Aufprall | zwei weitere Spruenge |
| Festungsprotokoll | der Boden bebt, solange die Aura steht | wer ihn schlaegt, fliegt zurueck | am Ende bricht der Boden auf |

| Hitze | Rang I | Rang II | Rang III |
|---|---|---|---|
| Kolbenschlag | haerter, setzt in Brand | Getroffene nehmen 20 % mehr Schaden von allen | der Boden reisst auf und explodiert |
| Eiserne Bastion | staerkere Druckwelle, wer den Schild trifft, brennt | speichert doppelt so viel, Druckwelle setzt in Brand | wachsende Lava |
| Dampfansturm | Glutspur | Gerammte brennen und nehmen mehr Schaden | Glutwoge nach vorn |
| Bebenhammer | wachsender Lavakrater | wer daran stirbt, explodiert | Vulkan mit 7 m Umkreis |
| Festungsprotokoll | die Aura brennt | jeder Schlag gegen ihn loest eine Explosion aus | am Ende platzen alle Brennenden |

| Heilig | Rang I | Rang II | Rang III |
|---|---|---|---|
| Kolbenschlag | jeder Schlagtreffer schildet die Gruppe | Ketten aus Licht ziehen Gegner heran | Treffer verkuerzen die anderen Abklingzeiten |
| Eiserne Bastion | schuetzt Verbuendete schon beim Heben | geblockter Schaden kommt zu 60 % als Licht zurueck, traegt 40 % des Schadens der Verbuendeten | Lichtwall haelt Geschosse und Gegner auf |
| Dampfansturm | befreit und schildet Verbuendete am Weg | geweihter Boden am Ziel | Fesseln aus Licht ziehen Gegner mit |
| Bebenhammer | zieht vor dem Sprung heran | Schutzfeld, das heilt | Gegner schlagen 30 % schwaecher zu |
| Festungsprotokoll | die Aura heilt, geblockter Schaden kommt zu 60 % als Licht zurueck | traegt 35 % des Schadens aller | 4 s lang kann niemand fallen |

**Kerben der Klinge:** Jeder Treffer ihrer Faehigkeiten und der letzte Schlag der Grundkette hinterlaesst eine Kerbe (haelt 8 s). Die fuenfte reisst den Gegner auf:
30 Schaden, und die Klinge heilt sich etwas. Rote Rauten unter dem Lebensbalken zeigen die Kerben, daneben steht das Gift.

**Pfade der Klinge:** *Blitzpfad*: Tempo, Spruenge, Aufladungen und Blitze, die ueberspringen. *Giftpfad*: Gift, das sich stapelt. *Dampfpfad*: Druck, der sich in schweren Schlaegen entlaedt.

**Gift:** Jeder Punkt beisst sechs Sekunden lang jede Sekunde. Ab 3 Gift ist der Gegner 30 % langsamer, ab 6 macht er 25 % weniger Schaden, bei 10 bricht er zusammen:
35 Schaden und 1,5 s Betaeubung (Bosse und Kolosse werden nicht betaeubt). Danach ist er 3 s gegen Gift gefeit.

**Druck:** Hoechstens 5 Punkte, jeder macht 4 % schneller und 5 % staerker. Nach 5 s ohne neuen Druck entweicht er. Fuenf Felder in der Leiste zeigen ihn.

| Blitzpfad | Rang I | Rang II | Rang III |
|---|---|---|---|
| Zwillingsbogen | 4 m in jede Richtung, durch Gegner hindurch | ein Blitzsprung zum Ziel mit drittem Schnitt | aufgerissene Gegner schicken einen Kettenblitz los |
| Schattenschritt | zwei Aufladungen | Blitze springen vom Getroffenen ueber | ein Todesstoss bringt ihn 4 s frueher zurueck und macht schneller |
| Wirbelsturm | 25 % schneller, mehr Lauftempo | jede Drehung verschiesst Blitze | je 2 Getroffene eine Drehung mehr, hoechstens 4 |
| Phantomwacht | Parade macht schneller und verkuerzt die Abklingzeit | Gegenblitz auf 4 Gegner | zwei Aufladungen, weiterer Schritt |
| Finsternistanz | weitere Spruenge, bis zu 4 mehr | jeder Sprung schlaegt Blitze | danach 35 % schneller, Todesstoesse verkuerzen die Abklingzeit |

| Giftpfad | Rang I | Rang II | Rang III |
|---|---|---|---|
| Zwillingsbogen | jeder Treffer vergiftet | aufgerissene Gegner verspritzen Gift | sterbende Vergiftete platzen und stecken andere an |
| Schattenschritt | 3 Gift | Giftwolke am Absprung | das Gift im Ziel wirkt auf einmal |
| Wirbelsturm | Giftwolke zieht mit | Gift wirkt 60 % staerker | am Ende platzt das Gift in allen Nahen |
| Phantomwacht | der Angreifer bekommt 4 Gift | Giftschleier waehrend der Parade | 1 s laengere Betaeubung, Gift fuer alle Nahen |
| Finsternistanz | jeder Hieb vergiftet | Giftnebel ueber dem Tanzplatz | das Finale laesst alles Gift platzen |

| Dampfpfad der Klinge | Rang I | Rang II | Rang III |
|---|---|---|---|
| Zwillingsbogen | Treffer bauen Druck auf | haerter, mit Rueckstoss | bei 5 Druck ein Dampfschlag |
| Schattenschritt | Ankunft stoesst alle zurueck | 2 Druck, haerter | Druck entlaedt sich und betaeubt |
| Wirbelsturm | jede Drehung baut Druck auf | Sog | am Ende platzt der Kessel |
| Phantomwacht | Parade gibt 3 Druck | Dampf haelt Geschosse auf | der Gegenhieb entlaedt den Druck |
| Finsternistanz | jeder Sprung baut Druck auf | 30 % schneller, haerter | Kesselexplosion nach dem Finale |

**Atem des Ronin:** Jede vollendete Faehigkeit 1 bis 4 gibt einen Punkt, eine Abwehr in der Eisenruhe einen weiteren (hoechstens drei). Das Himmelsiegel
verbraucht alle Punkte, jeder staerkt seine Hiebe um 12 %. Drei Lampen an der Klinge und drei Felder in der Leiste zeigen den Vorrat.

**Elementpfade des Ronin:** Neben Dampf, Hitze und Kaelte gibt es drei weitere Pfade. *Windpfad*: Laufen sammelt Boeen (hoechstens 5), der naechste Angriff verbraucht sie fuer mehr Schaden und Sturm; wer stehen bleibt, verliert sie.
*Schattenpfad*: Treffer hinterlassen verborgene Schnitte, die sich alle zusammen oeffnen, sobald man eine Sekunde innehaelt. *Naturpfad*: Blueten umkreisen den Helden (hoechstens 8), jede schwaecht einen Treffer ab, oder man schickt alle auf Gegner.

**Elementpfade des Feldschers:** Neben Blut, Licht und Technik gibt es drei weitere Pfade. *Wasserpfad*: Die Flut bringt zurueck, was die Gruppe in den letzten 4 s verloren hat; man wartet den grossen Treffer ab und antwortet sofort. Die Lebensleiste zeigt blau, was zurueckkommen kann.
*Naturpfad*: Sporen springen zwischen Gegnern und wachsen zu Heilpilzen, die Verwundete beim Hineinlaufen essen. *Windpfad*: Drei verschiedene Faehigkeiten hintereinander entfesseln einen Heilsturm.
Ansehen mit `--entwicklung 0/0/0/3/0/0` (Wind), `0/0/0/0/3/0` (Schatten), `0/0/0/0/0/3` (Natur).

**Elementpfade des Schuetzen:** *Wind*: Ein Gegner wird zur Beute; jeder weitere Treffer auf sie macht dich staerker gegen sie (10 Stufen), bei 10 entlaedt sich der Pfad.
*Gift*: Vergiftete leiden im Stehen wenig und mit jedem Meter Weg mehr; man jagt, stoesst und zieht sie. *Erde*: Eine Faehigkeit erschuettert Gegner, eine andere laesst sie bersten.
Ansehen mit `--entwicklung 0/0/0/3/0/0` (Wind), `0/0/0/0/3/0` (Gift), `0/0/0/0/0/3` (Erde).
**Elementpfade der Klinge:** Neben Blitz, Gift und Dampf gibt es drei weitere Pfade. *Schattenklinge*: Der eigene Schatten bleibt stehen und schlaegt jeden Treffer kurz darauf nach; man stellt ihn ins Rudel und kaempft woanders.
*Eisklinge*: Zwischen bis zu 5 Ankern spannen sich Faeden aus Eis; wer sie kreuzt, wird geschnitten und friert an, manche Raenge ziehen das Netz auf einen Schlag straff.
*Feuerklinge*: Feuer brennt heisser, je weniger Leben bleibt; unter 30 % glueht der Gegner als reif, und der letzte Hieb laesst das Feuer ueberspringen oder die Faehigkeit frueher zurueckkommen.
Ansehen mit `--entwicklung 0/0/0/3/0/0` (Schatten), `0/0/0/0/3/0` (Eis), `0/0/0/0/0/3` (Feuer).

**Pfade des Ronin:** Die Grundformen stossen niemanden zurueck, das bringt erst das Netz. *Dampfpfad*: Rueckstoss, mehr Schub und Tempo, Richtungswechsel.
*Hitzepfad*: Verbrennung, Flammenauren, brennender Boden, Explosionen. *Kaeltepfad*: Eisflaechen, eingefrorene Gegner und Hilfe fuer die Verbuendeten.

**Frost und Eis:** 3 Frost frieren einen Gegner 2,5 s ein. Der naechste Hieb einer Faehigkeit (kein Grundangriff) zersplittert ihn: 30 Schaden, bei Nachbarn in 3,5 m
10 Schaden und 1 Frost, dazu 6 Schild fuer Verbuendete in 8 m. Danach ist er 4 s gegen Frost gefeit. Bosse und Kolosse kann das Eis nicht halten: an ihnen birst es beim dritten Frost sofort mit 110 Schaden.
Auf eigenem Eis laufen Verbuendete 20 % schneller und laden Energie 60 % schneller. Eiswaende halten Geschosse und gewoehnliche Gegner auf.

| Kaeltepfad | Rang I | Rang II | Rang III |
|---|---|---|---|
| Sichelschlag | Treffer geben Frost, Verbuendete heilen 8 bis 32 je nach Ladung | die Klinge zieht eine Eisbahn | Eiswall, der beim Zerfallen einfriert |
| Susanoo | wer einen Traeger schlaegt, bekommt Frost | eine Eisflaeche folgt dem Helden | der Geist geht auf alle Verbuendeten ueber |
| Eisenruhe | die Parade friert den Angreifer ein | jeder Verbuendete in 6 m pariert ebenfalls | Absoluter Nullpunkt: Gegner und Geschosse in 12 m erstarren 2 s, der gesammelte Schaden bricht danach auf einmal aus |
| Wolkenpfad | 11 m weiter, lenkbar, 50 Schaden mehr; Eisklon am Start verspottet und zerspringt | Eisspur, beruehrte Verbuendete werden frei und geschildet | 45 Schaden mehr, zweiter Druck tauscht den Platz mit dem Klon |
| Himmelsiegel | friert beim Absprung alle Nahen ein | Eisboden, jeder Hieb schildet Verbuendete | drei Eisklone in der Luft greifen selbst an |

| Dampfpfad | Rang I | Rang II | Rang III |
|---|---|---|---|
| Sichelschlag | Rueckstoss waechst mit der Ladung | Rundumhieb, Umkreis waechst mit der Ladung | Dampfmal: platzt beim Tod des Gegners |
| Susanoo | Ausweichen stoesst Gegner weg | regelmaessige Dampfwellen | Angriffe setzen das Dampfmal oder zuenden es |
| Eisenruhe | staerkere Druckwelle mit Rueckstoss | Block halten und die Druckwelle aufladen | Dampfwolke haelt Geschosse auf und draengt Gegner weg |
| Wolkenpfad | 4 m weiter, lenkbar, 12 Schaden mehr | Rueckstoss und Dampfmal | 3 Aufladungen, je 5 s |
| Himmelsiegel | 40 % schneller | je 2 getroffene Gegner ein Hieb mehr, hoechstens 6 | erster Druck Sog, zweiter Druck der Sturm |

| Hitzepfad | Rang I | Rang II | Rang III |
|---|---|---|---|
| Sichelschlag | setzt in Brand, staerker mit der Ladung | Lava entlang der Flugbahn | Getroffene ueberhitzen und explodieren |
| Susanoo | Flammenmantel | Treffer in der Ruestung zuenden und schueren | am Ende ueberhitzen alle Brennenden im Umkreis |
| Eisenruhe | Druckwelle setzt in Brand | Block halten: die Hitze waechst auf 6 m | der parierte Angreifer ueberhitzt |
| Wolkenpfad | Feuerspur | frisst das Feuer im Weg und kommt schneller zurueck | alle Getroffenen explodieren hinter ihm |
| Himmelsiegel | jeder Hieb schuert das Feuer | Feuerkreis waechst auf 7 m | Hieb nach oben reisst den Boden auf, 1,5 s spaeter eine riesige Explosion |

**Feuer:** Brennen ist Schaden je Sekunde, den weitere Hitze schuert (hoechstens 12 je s). Fressen loest den Rest sofort und doppelt aus. Ueberhitzte
Gegner gluehen immer roeter und platzen dann, auch wenn sie vorher sterben.

**Pfade des Feldschers:** *Blutpfad*: der Schadenspfad, jede Faehigkeit greift an und heilt dadurch. Entzogenes Leben fliesst zum am schwersten Verletzten, offene Wunden reissen auf einmal auf, eigenes Blut
staerkt die Heilung, die Gruppe teilt ihre Treffer. *Lichtpfad*: beugt vor. Ein Engel faengt den toedlichen Treffer ab, Lichtstrahlen treffen Gegner und heilen Freunde, geweihter Boden loest Verlangsamungen,
Geblendete schlagen schwaecher zu. *Technikpfad*: arbeitet von allein. Naniten springen zum naechsten Verletzten, Blitzspulen verbinden sich zu einem Bogen, Drohnen suchen Verletzte, Uebertaktung verkuerzt
die Abklingzeiten der Gruppe. Ansehen mit `--studio --bildfolge --showcase 2 --camera 0,10,20 --entwicklung 3/0/0` (Licht `0/3/0`, Technik `0/0/3`).

**Ruestung nach Gewicht:** leicht = Klinge und Feldscher, mittel = Schuetze und Ronin, schwer = Bollwerk. Klassen eines Gewichts koennen dieselben
Teile tragen; Waffen bleiben bei ihrer Klasse.

**Entwicklung:** Jede Faehigkeit hat drei eigenstaendige Pfade und drei Elementpfade zu je 27 Knoten. Der Windpfad des Ronin ist schon in neun Ebenen mit je drei Möglichkeiten gebaut, von denen man eine nimmt und die sich frei mischen lassen. Ein Held geht immer nur einen Pfad, mit allen Faehigkeiten, Grundangriff, Ausweichen und Flug;
außerhalb des Kampfs wechselt er frei, der Ausbau jedes Pfads bleibt erhalten. Je weiter ausgebaut, desto praechtiger die Animationen.
Punkte gibt es je Stufe. **K** oeffnet die Werkstatt mit Vorschau an einer Uebungspuppe im leeren Vorfuehrraum. Die Werte stehen in
`assets/abilities/*.json`, Aufbau und Werkzeuge in `docs/FAEHIGKEITEN.md`.

**Legendäres Aussehen:** Jeder der sieben Weltbosse lässt eine eigene Sammlung fallen: je Klasse ein Set aus fünf Teilen und einen
Waffensatz. Selten liegt bei jedem gefallenen Titanen ein Stück der achten, der Finsternis (zusammen 32 Sets, 160 Rüstungsteile, 32 Waffen). Die Stücke ändern nur das Aussehen, nie Werte oder Fähigkeiten; wer alle fünf Teile
eines Sets zeigt, bekommt dessen Lichterspiel. **I** öffnet das Fenster zum Anziehen und Eintauschen. Zum Ausprobieren:
`--beute admiral`. Regeln, Namen und Aufbau in
[docs/LEGENDAERE_AUSRUESTUNG.md](docs/LEGENDAERE_AUSRUESTUNG.md).

Alle fünf Fähigkeiten einer Figur in vier Phasen: `--studio --bildfolge --showcase 0..9 --camera 0,10,20`. Wege, Trefferflächen,
Radien und Zeitmarken im laufenden Spiel: `--faehigkeiten-debug`. `game/sim/combat_net.*` enthält Server, vorhersagenden
Client und eine simulierte Leitung (Latenz, Schwankung, Verlust); eine echte Netzwerkverbindung gibt es noch nicht.

- **Kontrolle:** Betäubung unterbricht eine Ausholbewegung (der Telegraph verschwindet, „UNTERBROCHEN“).
  Die Druckmeisterin ist gegen jede Kontrolle immun; Kesselkolosse lassen sich unterbrechen und betäuben,
  aber nicht ziehen oder stoßen.

- **Bedrohung:** jeder Gegner führt eine Bedrohungstabelle (Schaden × Klassenfaktor, Heilung zieht auch);
  er greift den Spitzenreiter an und wechselt erst bei 10 % mehr; Spott erzwingt das Ziel für einige Sekunden.
  Gilt in der offenen Welt, für Meuten und die Druckmeisterin.
- **Gruppe:** fünf Plätze (`game/sim/party.*`), jeder {Spieler | Bot, Klasse, Figur}. Freie Plätze füllt
  `fillWithBots` nach Bedarf: erst Verteidiger, dann Heiler, dann Schaden (deterministisch aus dem Seed).
  Man startet allein auf Stufe 60 mit freien Entwicklungspunkten; Bots mit `--bots 0..9`, `--party-size 1..10`
  oder im Spiel **P**, eine niedrigere Mindeststufe mit `--stufe 1`. Kleinere Gruppen machen die Unterstadt leichter (Gegner ×0,5 allein bis ×1,0 zu fünft).
- **Bots** erzeugen dieselbe Absicht (`Intent`: Laufen, Angriff, Fähigkeit, Ausweichen) wie die Tastatur und
  laufen durch denselben Code; ein späterer Netzwerkspieler übernimmt einfach einen Bot-Platz.
  Verteidiger halten Bedrohung und drehen Gegner von der Gruppe weg, Heiler halten Abstand und heilen nach
  Bedarf (Notheilung unter 35 %), Schaden greift das Ziel des Verteidigers an und weicht Telegraphen aus.
  Bots wirken Faehigkeiten, sobald die Abklingzeit es erlaubt und die Lage passt, und heben ihre Energie fuer
  Ausweichsprints aus Telegraphen auf (seitlich aus Kegeln und aus Kreisen unter ihnen, sonst radial hinaus).

## Dampfstadt

Der Startbereich ist ein ummauerter Steampunk-Bezirk (Dampf statt Strom), 300 x 300 m um den Spawn:
Ziegel- und Eisen-Mietshäuser (3–8 Geschosse, Mansard-, Sattel- und Flachdächer, Messingkuppeln),
Fabrikhallen mit Sheddächern und Schloten, Kopfsteinpflaster mit Straßenbahnschienen, Bürgersteige,
Gaslaternen, Dampfgullis, Rohrbrücken, Ladenschilder, ein Marktplatz mit Zahnrad-Denkmal und
Marktständen, Stadtmauer mit Tortürmen; draußen Schlackehalden und tote Bäume.

- **Plan** (`game/content/city.*`, ohne GPU, deterministisch): Bauplatzsuche, Straßenraster
  (Ring, Alleen, Straßen, Gassen), Blöcke, Parzellen, Gebäude, Möblierung, Kollision, Spawn,
  Lichter (`CityLight`), Dampfquellen (`CitySteam`), Bauplatz der Unterstadt (`cityDungeonSite`) und
  ein Wegenetz mit Interessenpunkten für NPCs (`CityNav`). Das Gelände wird per Plateau in der
  Höhenfunktion (C++ und GLSL) auf Straßenniveau eingeebnet; Wald, Felsen und Gras bleiben draußen.
- **Baukasten** (`game/content/buildings.*`): Fassadenfelder, Gesimse, Dächer, Kuppeln, Möbel als
  instanzierbare Module mit bis zu drei LOD-Stufen in echten Maßen (Geschoss 3,5 m, Pflaster ~12 cm).
  Ferne Fassaden sind ein einziges Quad, dessen Fenster der Shader zeichnet.
- **Rendering** (`engine/render/static_props.*`, `shaders_city.hpp`): ~13 000 Instanzen, ein
  Compute-Pass cullt gegen Kamera und alle Kaskaden und wählt die LOD-Stufe, dann ein
  `glMultiDrawElementsIndirect` pro Ansicht – pro Frame keine CPU-Arbeit pro Instanz. Weltprojizierte
  UVs (Module dürfen gestreckt werden), Ruß, aufsteigende Nässe, nasse Straßen, leuchtende Fenster und
  Laternen ab der Dämmerung. Materialien (Ziegel, Pflaster, Nieteisen, Messing/Grünspan, Schiefer,
  Rußglas, Bretter, Stein) backt `mm_texbake` als Satz `city`.

## Stadtbewohner (NPC-KI)

Bis zu 500 Stadtbewohner (`--npcs <n>`, 0 = keine) beleben Straßen und Marktplatz: Arbeiter pendeln
zwischen Haustür, Fabriktor und Wirtshaus, Händler stehen hinter ihren Ständen und preisen Ware an,
Laternenanzünder gehen in der Dämmerung die Gaslaternen ab, die Stadtwache in Dampfrüstung geht
Streife, Bettler und Flaneure sitzen auf Bänken, Gassenkinder rennen herum, Trägerautomaten
schleppen Kisten. Wer einen Feind sieht, flieht und ruft um Hilfe; Wachen in Hörweite eilen herbei
und kämpfen über die Kampfsimulation mit. Spieler werden angesehen, gegrüßt und umgangen; Sprüche
(deutsch, mit Abklingzeit) erscheinen über den Köpfen.

Angriffe zerschlagen Strasseninventar (Bänke, Fässer, Kisten, Kübel, Karren, Laternen, Marktstände). Nach ein paar
Sekunden kommt jemand aus der Stadt, schimpft hörbar und hämmert alles Stück für Stück wieder zusammen; wer dabei im Weg
steht, wird weggeschickt. Ansehen: `--zerschlagen 9 --sequence 1200,60`.

- **Navigation** (`game/sim/nav.*`): Wegenetz aus `CityNav`, A* mit Routen-Cache, Funnel-Glättung
  innerhalb der Wegbreiten, ORCA-Ausweichen (gegeneinander, vor Spielern, vor Laternen, Bänken,
  Ständen), räumlicher Hash.
- **Entklemmen**: Ziele werden geprueft (nicht in Gebaeuden, Mauern oder abgeschlossenen Hoefen), ein
  Wegpunkt gilt erst als erreicht, wenn der naechste frei sichtbar ist, und wer von der Spur
  abgedraengt wurde, kehrt zuerst zum naechsten frei erreichbaren Knoten zurueck. Kommt jemand seinem
  Wegpunkt nicht naeher, eskaliert es: seitlich ausweichen (1 s), andere Seite (2,5 s), neuer Weg (4 s),
  neues Ziel (7 s), zuletzt kurz ohne Ausweichen durch das Gedraenge schieben (10 s), nie teleportieren.
  `build-check/mm_stuckprobe` (ohne GPU) laesst Stadtvolk und Gegner einige Minuten laufen und listet
  jeden, der laenger als `--threshold` Sekunden festsitzt, mit Ort und Grund (Szenarien `--list`);
  der Test `NPC-Festsitzen` haelt das als Regression fest.
- **Verhalten** (`game/sim/npc.*`): Utility-KI über Bedürfnisse und Tagesplan (Spielzeit, `--time`)
  mit Hysterese, Sichtkegel und Kampflärm, Fliehen/Nachsehen/Eingreifen. `NpcMind` ist die
  Schnittstelle für Dialog und Absichten (heute Regeln, später ein Sprachmodell auf dem Server).
  Deterministisch (Seed), ohne GPU, im Test und auf dem Server lauffähig.
- **KI-LOD**: nah (< 40 m) jeder Tick mit ORCA, mittel jeder 2., fern jeder 4. Tick, drinnen nur
  der Tagesplan. 300 NPCs kosten ~0,1–0,15 ms CPU pro Tick (Test `NPC-Leistung`, `--profile`: NPC-Sim).
- **Darstellung** (`game/crowd.*`, `game/content/model_cache.*`, `game/sim/npc_anim.*`): 24
  geformte Modellvarianten (nach Rolle), pro NPC umgefärbt; prozedurale Körpersprache mit
  festen Füßen (Schrittlänge teilen Simulation und Animation), dieselbe Leerlauf-Ebene wie die Kaempfer
  (Atmen, Umschauen, Varianten je NPC versetzt) und Spezies-Gangart. Animations-LOD: < 20 m jeder Frame,
  < 50 m jeder 2., darüber jeder 4.; außerhalb des Bildes eingefroren oder verworfen.
  `--simulate town` setzt einen Angreifer auf den Marktplatz (Szenen `npcs`, `town`).

## Gegnerfraktionen

Datengetriebene Gegner aus `assets/enemies/*.json` (Werte, Faehigkeiten, Bossphasen, Streifen, Beute, Auftraege; aenderbar ohne
Neuuebersetzen), handmodelliert mit drei LOD-Stufen und einem gemeinsamen Atlas je Fraktion. Fertig sind die
**Rostbuben** (Schrottdieb, Spaeher, Kesselbrecher, Schrottbaron) mit Hinterhalten, Fallen,
Bodenwarnungen, Erfahrung, Beute und vier Auftraegen, und der **Moorzirkel** (Mooskappling,
Schilfgaenger, Moorwaechter, Moorhueter) mit verlangsamenden Pfuehlen und nachwachsendem Leben, die **Aschenspul-Giesserei**
(Aschenkriecher, Patrouillenautomat, Hochofenkoloss, Schmiedeherr) mit Frontpanzerung und Ueberhitzen, der
**Schwarzdampf-Bund** (Akolyth, Schattenritter, Bundwaechter, Erzbischof des Bundes) mit Fluchmalen und magischen Barrieren, die
**Himmelsmessing-Korsaren** (Deckmatrose, Gleiterspaeher, Entergardist, Korsarenadmiral) mit Gleitern, Spruengen und Verstaerkung aus der Luft und das
**Chronophagen-Dominium** (Zeitirrlicht, Leerenwaechter, Zeitgolem, Monarch der Chronophagen) mit Teleporten, Echos, Zeitfeldern und Zurueckspulen. Gegner haben keine Stufe: jede Fraktion ist gleich
stark und gehoert zu einer Karte. Statt fester Lager
ziehen zufaellige Gruppen durch die Gebiete, auch durch die Stadtbezirke. Felder, Werkzeuge und Vorschaubefehle: [docs/GEGNER.md](docs/GEGNER.md).
`--gegner <id|fraktion|all>` zeigt die Modelle, `--gegner-animation <name|alle|streifen>` ihre Bewegungen, `--simulate gegner` einen Kampf.

## Weltereignisse

Jede Karte ist ein Bezirk mit eigenem Lauf: Alltag, Vorzeichen, Angriff eines Titanen, Nachspiel, Wiederaufbau, Fest. Die Titanen sind 87 bis 114 m
hoch, ziehen auf wechselnden Wegen durch die ganze Stadt zu ihrem Ziel und reissen dabei echte Haeuser ein; die Ruinen bleiben, bis sie hinter Geruesten wieder
wachsen. Erhebt sich ein Titan, scheitern alle anderen Ereignisse, und bis zu seinem Ende zaehlt nur er: Bewohner fliehen, Stadtwachen kaempfen und fallen.
Der Zustand der Welt wird gespeichert. **O** oeffnet die Weltlage.

| Karte | Titan |
| --- | --- |
| Innenstadt | Malachar, Erzbischof der Schwarzen Messe |
| Industriebezirk | Ferrum, der Schmiedeherr |
| Hafenviertel | Aetherion, der Himmelsadmiral |
| Die Tiefe | Gildrax, der Schrottbaron |
| Wissenschaftsbezirk | Aeon, der Chronophagen-Monarch |
| Aussenbezirk | Mossgrave, Hueter des Moores |
| Atoxic | Sanctum-09, die Reaktorkathedrale |

Dazwischen startet ein Direktor laufend kleinere Ereignisse an handgesetzten Orten, passend zur Phase und zur Fraktion der Karte.
Mal wird verteidigt oder bewacht, mal mit **E** etwas geoeffnet, geloescht oder verschlossen, ein Wagen begleitet, ein Dieb verfolgt oder
etwas Entlaufenes eingefangen.

Definitionen: `assets/districts/*.json` und `assets/events/*.json`, Aufbau und Vorschaubefehle in [docs/WELTEREIGNISSE.md](docs/WELTEREIGNISSE.md); Ausprobieren: `--map innenstadt --ereignis marktueberfall`. Entwurf und Stand:
[docs/OPEN_WORLD.md](docs/OPEN_WORLD.md).

## Held und Aussehen

`C` oeffnet das Heldenfenster mit den Seiten Ausruestung und Aussehen (`TAB` oder Klick auf den Reiter). Die Aussehen-Seite
waehlt Rasse, Geschlecht, Gesicht, Frisur bzw. Maehne, Bart, Haar-, Bart-, Haut-, Fell- und Augenfarbe sowie bei Automaten
Kopf, Metall-Finish und Leuchtfarbe; angeboten wird nur, was zu Rasse und Geschlecht passt. Die eigene Figur ist die
Vorschau: drehen mit `Q`/`E` oder Ziehen mit der Maus, zoomen mit `R`/`F` oder Mausrad bis zum Kopf, die Kopfbedeckung
ist ausblendbar (auch im Esc-Menue unter KOPFBEDECKUNG); das gilt dann im ganzen Spiel. Die Wahl gilt fuer alle Klassen und steht im Spielstand. Headless:
`--ui aussehen,ratfolk,mane_r_crest,kopf`.

## Spielstand

Fortschritt wird automatisch gespeichert: Stufe, Erfahrung, Kronen, Gegenstaende, Auftraege, Beutebonus,
Schluesselsteinstufe, Raenge der Faehigkeiten, Klasse, geaenderte Ausruestung, Aussehen und Kartenmarkierungen. Die Datei liegt unter
`~/.local/share/mmairpg/spielstand.json` (Windows: `%APPDATA%\mmairpg\`). `--spielstand <datei>` waehlt eine andere,
`--ohne-speichern` laedt und schreibt nichts. Screenshot-, Studio- und Simulationslaeufe speichern nicht. Eine
unlesbare Datei bleibt unangetastet, die Sitzung wird dann nicht gespeichert.

## Ton

Die Klaenge sind CC0-Aufnahmen mit prozeduraler Synthese als Rueckfall: liegt `assets/audio/<name>_<n>.wav` vor, nimmt die
Klangbank diese Varianten, sonst (fehlende Datei) synthetisiert sie den Klang beim Start (deterministisch aus dem Seed; ~9 MB
16-Bit-PCM, parallel in ~0,1 s). Regeln, Namen und Quellen der Aufnahmen: `assets/audio/LICENSES.md` (derzeit
alle 116 Klaenge als Aufnahmen, 397 Dateien, jede mit Quelle). Klangwelt: Messing, Eisen, Dampf, Ventile, Uhrwerk - nichts Elektrisches.
Die Synthese zielt auf realistisch statt verspielt: keine Tonhoehen-Sweeps, keine reinen Sinustoene oder
Glocken; Aufschlaege sind viele unharmonische, schnell gedaempfte Moden plus Rauschtransient, Hiebe bandgefiltertes
Rauschen im Tempo der Klinge, Schritte Ferse + Ballen mit Untergrundkoernung. Jeder Abspielvorgang variiert
leicht (Tonhoehe +-3 %, Helligkeit, Pegel), Schritte und Treffer haben 5 bis 6 Varianten, und nie kommt dieselbe zweimal nacheinander.

- **Kampf:** Schwert-Whoosh je Combo-Schlag, Treffer (Klinge, stumpf, Metall, Automat), kritische Treffer mit eigenem Schlag, Tod, Ausweichen, Landung (lauter
  bei tiefem Fall), Schritte im Takt der Schrittphase je Untergrund (Pflaster in der Stadt, Gras, Gitter in der
  Unterstadt; Automaten schwer und metallisch, Rattenvolk leiser und heller), Querschlaeger, wenn eine Kugel eine Wand trifft.
- **Grundangriffe je Klasse** (`swingCue`/`hitCue` in `game/sim/sound_cues.hpp`; Gegner behalten den Schwert-Whoosh):
  Bollwerk = duenner, schneller Saebel, der Schildstoss trifft als schwere Eisenplatte mit Koerper-Wumms; Feldscher =
  Stab aus Holz und Messing mit klirrendem Laternenglas und Kette, die Funkenglut-Heilung knistert leise am
  Verbuendeten; Klinge = kurze, schwere Hackmesser abwechselnd links/rechts, das Kreuz-Finale hackt doppelt;
  Schuetze = eigener, leichterer Gewehrknall pro Schuss (Knall + Druckstoss, 5 Varianten, leise genug fuer
  Dauerfeuer alle 0,42 s; die Dampfbuechse-Faehigkeit bleibt schwerer) und Ventilzischen in der Abkuehlpause.
- **Klassenfaehigkeiten:** jede hat einen Klang beim Ausholen und einen bei der Wirkung, ausgeloest von denselben
  Zeitmarken wie Treffer und Effekte (`abilityMarkSound`, `game/sim/sound_cues.hpp`); Schritte, Schuesse und der
  Abbruch klingen eigens.
- **Stimmen:** Helden stoehnen, rufen und schreien je Geschlecht (Tonhoehe nach Volk), jede Gegnerfraktion hat eigene Laute fuer
  Angriff, Schmerz und Tod (Raenge klingen tiefer), der Titan bruellt beim Erwachen, Taumeln und Sterben. Eine Kehle spricht nie doppelt (`VoiceGate`).
- **Rufe im Kampf:** Helden haben je Faehigkeit drei Ausrufe und Worte fuer Verletzung, Siegesserie, Ausweichen, gefallene Gefaehrten und Titanen. Gegner und Bezirksverteidiger rufen ihre Faehigkeiten,
  drohen, jubeln und fuerchten sich mit der Stimme ihrer Fraktion. Jeder der sieben Titanen droht mit eigener Stimme vom Vorzeichen bis zum Sturz; seine Worte stehen gross im Bild (`game/battle_speech.cpp`, `game/sim/titan_speech.*`).
  Auch die sechs Fraktionsbosse stellen sich vor, drohen, toben und sterben mit eigenen Worten (`game/sim/boss_speech.*`).
- **Ton einstellen:** im Escape-Menue unter "TON UND LAUTSTAERKE" gibt es Regler fuer Gesamt, Effekte, Umgebung, Musik und Stimmen (Pfeiltasten links/rechts oder mit der Maus ziehen); "HELDENSTIMME" aendert den Klang des eigenen Helden (tiefer, normal, heller).
- **Gesprochene Zeilen:** die fuenf Klassen rufen beim Einsatz ihrer Faehigkeiten einen kurzen Satz (Frau und Mann mit eigener Stimme, die Ultimates immer,
  die uebrigen gelegentlich; jeder Pfad hat eigene Saetze, der Ronin dazu Rufe fuer Platztausch, Splitter und Parade), Bewohner sprechen Gruss, Flucht und Ausweichen, wenn sie nah sind. Sprechblasen gibt es nicht: was Leute sagen, ist nur zu hoeren, von dort, wo sie stehen (nur die Worte der Titanen stehen dazu gross im Bild). Die Stimmen sind KI-erzeugt
  (Qwen3-TTS, Apache 2.0, `assets/voice/LICENSES.md`), Texte und Sprecher stehen in `assets/voice/lines.json`, neu gesprochen wird mit `tools/voice/generate_lines.py`.
- **Musik:** jeder Bezirk hat ein eigenes, KI-komponiertes Stueck fuer den Tag und eins fuer die Nacht, die Unterstadt ein weiteres (`tools/music/district_themes.py`), dazu Kampf- und Bossmusik (CC0; alles in `assets/music/`, Ogg Vorbis ueber stb_vorbis). Jeder der sieben Titanen hat dazu ein eigenes, KI-komponiertes Thema und ein wilderes fuer den letzten Abschnitt (`tools/music/titan_themes.py`). `MusicDirector`
  (`game/sim/music_director.hpp`) waehlt die Stimmung: Kampfmusik erst nach 1,5 s Gefecht, Ruhe erst nach 7 s. `MusicPlayer` (`engine/audio/music.*`) blendet
  ueber, Erkundungsmusik geht dort weiter, wo sie aufhoerte. Ein kritischer Treffer oder Kill drueckt Musik und Atmosphaere kurz weg. `--ohne-musik` schaltet sie ab.
- **Warnungen:** jede Gegner-Ausholbewegung (Telegraph) kuendigt sich mit anschwellendem Zischen ueber schneller
  werdender Ratsche und kurzem Dampfpfiff an, die Bossin mit tiefem zweitoenigem Dampfhorn; Flaechenangriffe enden in
  einem Dampfstoss.
- **Oberflaeche** (Ui-Bus, ohne Raum): Faehigkeit ausgeloest (Hebel rastet ein), nicht bereit (stockendes Ventil),
  Zielwechsel (Skalen-Tick), Gruppenfenster auf/zu (Ratsche und Riegel).
- **Atmosphaere** (Ambience-Bus, nahtlose Schleifen mit Kreuzblende an der Nahtstelle, leise unter dem Spiel: etwa
  -40 dBFS RMS im Freien, -37 in der Stadt, -36 in der Unterstadt): offene Welt (weicher Wind in langsamen Boeen, ferne
  Stadt), Dampfstadt (Pumpwerk-Stampfen, fernes Zischen, gelegentlich Eisengeklapper; nach der Plateau-Maske), Unterstadt
  waehrend eines Laufs (tiefes Grollen, Rohrresonanzen, Tropfen, aechzende Rohre). Beim Ortswechsel blenden die
  Schichten in ~2 s mit konstanter Leistung ueber (`engine/audio/ambience.hpp`). Dampfventile (Stadt und Unterstadt)
  zischen positioniert in Schleife; hoechstens 4 Stimmen, nach Abstand gestartet/gestoppt.
- **Hall:** Schroeder/Freeverb-Netz im Audio-Thread (feste Puffer, blockweise, keine Allokation) auf einem Send der
  Sfx- und Atmo-Stimmen (UI nie): kaum hoerbar im Freien, leicht in den Stadtstrassen, gross und nass in der Unterstadt.

Ein eigener Mixer (48 kHz Stereo, 48 Stimmen mit Verdraengung, hoechstens 6 je Klang, Entfernung ab dem Helden, Panorama ab der Kamera, Tiefpass mit Abstand,
Hall-Send, Limiter) laeuft im Audio-Thread; miniaudio (`third_party/miniaudio`, Public Domain/MIT-0) liefert nur das
Ausgabegeraet. **L** schaltet stumm, **+/-** aendern die Lautstaerke; `--no-audio`, `--volume 0..1`. Ohne Geraet
laeuft das Spiel stumm weiter. `mm_audiorender --out <dir> [--recordings <dir>]` schreibt alle Klaenge als WAV, dazu `mix_kampf.wav`,
`mix_faehigkeiten.wav` (alle Faehigkeiten, Warnungen, Granate), `mix_angriffe.wav` (Grundangriffe aller Klassen), `mix_gefecht.wav` (ein Gefecht mit Musik und Stimmen) und `mix_atmo.wav` (Welt -> Stadt -> Unterstadt mit Hall).

## Minimap

Oben rechts sitzt eine runde Karte mit gealtertem Messingrand (Nieten, Patina) und einem **N** am Rand.
Sie dreht sich mit der Kamera (Blickrichtung zeigt nach oben); **N** schaltet auf "Norden oben" und zurueck.

- **Oberwelt:** vergilbtes Vermessungsblatt aus dem Heightfield (Schummerung von Nordwesten,
  Hoehenlinien alle 10 m, jede fuenfte kraeftiger, Wasser mit Uferlinie), darueber die Dampfstadt aus
  dem `CityPlan` (Strassen hell, Marktplatz, Gebaeudegrundrisse in Tusche, Stadtmauer). Radius 70 m;
  ausserhalb des gebackenen Ausschnitts (1280 m um die Stadt) schraffiertes leeres Blatt.
- **Unterstadt** (waehrend eines Laufs): dunkles Glas mit Phosphor-Umrissen, 5-m-Raster und Scanlines,
  Radius 45 m. Nebel des Krieges pro Raum: ein Raum erscheint, sobald man ihm auf 3 m nahekommt; die
  Kesselhalle (Boss) ist bernsteinfarben und wird markiert, sobald sie entdeckt ist.
- **Markierungen:** Spieler als Pfeil in Blickrichtung in der Mitte; Gruppe als Punkte in Rollenfarbe
  (Verteidiger blau, Heiler gruen, Schaden bernstein; ausserhalb als Pfeil am Rand); Feinde rot, nur im
  Kampf (dann auch am Rand) oder innerhalb von 40 m; Boss als Raute; Haendler (NPC-Rolle Haendler) als
  goldener Ring; Lift-Foerderturm als Messingquadrat (am Rand, wenn weiter weg), in der Tiefe der Liftkorb.
- **Kosten:** beide Ebenen werden einmal beim Laden auf der CPU gebacken (Job-System, ~80-100 ms,
  1024x1024 + bis 512x512 RGBA8 = ~5 MB VRAM) und danach nie wieder. Pro Frame: ein Quad (~230x230 px,
  ein Texturzugriff pro Pixel, Drehung und Maske im Fragment-Shader, << 0,05 ms GPU) und die Markierungen
  ueber den Sprite-Batch (2-3 Draw Calls, feste Markerliste ohne Heap-Allokation).
- Code: `game/content/minimap_map.*` (GL-frei: Backen, Welt->Karte-Transformation, Randklemmung,
  Markerauswahl; getestet in `tests/test_game.cpp`), `game/minimap.*` (Texturen, Shader, Zeichnen).
  Das Instanz-Panel (Zeit, Feinde, Tode) steht jetzt unter der Karte.

## Code-Struktur

```
engine/core       Mathe (Vec/Quat/Mat4/Frustum), RNG, Rauschen, Job-System, CPU-Profiler
engine/gfx        GL-4.5-Loader, DSA-Wrapper, Ring-Buffer, GPU-Timer, Shader, UI (Sprite-Batch mit Distanzfeld-Text
                  und Formen, Schrift-Atlas aus TrueType mit Pixelschrift als Ersatz)
engine/terrain    Höhenfunktion (identisch in C++ und GLSL), CDLOD-Renderer
engine/render     Renderer-Pipeline, Atmosphäre, Vegetation, Gras, Mesh-Pool, Textursynthese
engine/anim       Skelett, FK, analytisches Two-Bone-IK
engine/net        Netzwerkprotokoll + Snapshot-Interpolation (für den späteren MMO-Teil)
game/content      Materialien, Bäume/Felsen/Figurenteile, Platzierungsregeln
game/sim          Figuren-Animation, Welt-/Kampfsimulation; classes (Klassen/Fähigkeiten), party (5 Plätze, Bots),
                  skills (Bedrohung, Fähigkeiten, Geschosse), bots (Bot-Absicht)
game/game.cpp     Client: Kamera, Eingabe
game/hud.cpp      HUD, Profiler, Pausenmenue (Aussehen und Bausteine in game/ui/hud_kit.*, Glyphen in game/ui/hud_icons.*)
game/minimap.*    Minimap oben rechts (gebackene Karte + ein Quad pro Frame; Logik in game/content/minimap_map.*)
tests/            20 Tests (Mathe, IK, Job-System, Heightfield, Meshes, Platzierung, Kampf, Netz)
web/              früherer 2D-Prototyp (TypeScript/WebGL2)
```

Frühere Stände (2D-Tiles, Voxel-3D) liegen in der Git-Historie.

## Nächste Schritte

- Fotorealistische Material-Rezepte (Streu-/Schichtaufbau statt Rauschen), Fantasy-Materialien.
- Wald auf schwachen GPUs: Overdraw der Alpha-Test-Karten (Depth-Prepass oder Impostoren).
- Charakter-Editor (Spezies, Körper, Gesicht, Farben, Kleidung, Prothesen; Orbit-Kamera, Werte-Panel).
- Prothesen-Werte in der Simulation, Industrie-Unterstadt als Dungeon unter der Dampfstadt.
- Dampfstadt: Gaslicht als Punktlichter, Dampfpartikel, NPCs auf `CityNav`, Innenräume, POM für Pflaster.
- Hi-Z-Occlusion-Culling, Impostoren für ferne Bäume.
- Netzwerk-Transport + Server auf Basis von `game/sim` (läuft bereits ohne GPU).
