# Spiel testen

Kurzanleitung zum Bauen, Spielen und Prüfen von MMAIRPG. Architektur und Features: [README.md](README.md).

## 1. Voraussetzungen

- Linux oder WSL2, GCC 13 oder Clang, CMake ≥ 3.20, Ninja (optional), `libglfw3-dev`.
- GPU mit **OpenGL 4.5**. Mindestanforderung ist eine **RTX 2060** (niedrigste Stufe, 1080p, 60 fps).
- **WSL2:** Mesa nimmt sonst llvmpipe oder die iGPU. Vor jedem Start von Hand:

  ```bash
  . tools/gpu-env.sh        # wählt den d3d12-Treiber und die NVIDIA-Karte
  ```

  Die Startausgabe muss `OpenGL: ... D3D12 (NVIDIA ...)` zeigen, nicht `llvmpipe`.
  Die Skripte unter `tools/` machen das selbst.

## 2. Bauen

Empfohlen: das Prüfskript. Es baut warnungsfrei (`-Werror`), führt alle Unit-Tests aus und rendert
5 Frames als Smoke-Test (jeder Shader wird vom echten Treiber übersetzt).

```bash
tools/check.sh            # Ergebnis: drei "ok:"-Zeilen; Binary liegt in build-check/
```

Alternativ von Hand:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## 3. Spielen

Am einfachsten mit dem Startskript im Projektordner. Es wählt die GPU, baut bei Bedarf
inkrementell (Release, `build/`) und reicht alle Argumente ans Spiel weiter:

```bash
./start.sh                          # Standardwelt, Seed 1337
./start.sh --quality potato         # niedrigste Stufe
./start.sh --simulate dungeon       # direkt in die Instanz
./start.sh --no-build --seed 42     # ohne Bauen starten
./start.sh --software               # ohne GPU (llvmpipe, sehr langsam)
```

Oder von Hand:

```bash
. tools/gpu-env.sh
./build-check/mmairpg --seed 1337                  # Fenster, Standardstufe
./build-check/mmairpg --seed 1337 --quality potato # niedrigste Stufe (Zielhardware RTX 2060)
./build-check/mmairpg --class bollwerk             # Klasse: bollwerk|feldscher|klinge (Standard)|schuetze
./build-check/mmairpg --bots 2                     # nur zwei Bots (Gruppe aus 3); --party-size 1 = ganz allein
```

**Steuerung:** WASD laufen · Shift sprinten · rechte Maustaste halten Kamera drehen (Pfeiltasten links/rechts
auch) · Mausrad Zoom · LMB (oder J) Grundangriff der Klasse · **1–8 Klassenfähigkeiten** · Leertaste springen · V Ausweichsprint ·
Z (oder Y) Waffe ziehen/wegstecken · kein Blocken · **P Gruppenfenster** (darin **F** mit Bots auffüllen, **X** Bot entfernen) ·
E Lift/Lohnkiste · **M Bezirkskarte mit Ereignissen** · N kleine Karte nordwaerts/mitdrehend · L Ton an/aus · +/- Lautstärke · F1 HUD · F2 Qualitätsstufe ·
F3 Profiler (GPU-Zeit pro Pass) · F11 Vollbild · F5–F10 Schatten/SSAO/Bloom/FXAA/Gras/Vegetation · T Zeitraffer ·
**Esc Menü** (Weiterspielen · Steuerung · Klasse wechseln · Spiel beenden; Maus oder Pfeile/W S + Enter, Esc zurück)

**Vollbild:** `./build-check/mmairpg --fullscreen` oder F11 im Spiel. Unter WSL randlos ueber X11 (Standard);
`MM_GLFW_PLATFORM=x11|wayland|auto` und `MM_FULLSCREEN=borderless|exclusive|auto` schalten um (siehe Probleme).

**Was man ausprobieren sollte**

| Was | Wie |
|---|---|
| Kampf in der offenen Welt | Gegnern folgen, Combo, Sprung, Ausweichsprint (V) in alle Richtungen (ohne Eingabe nach hinten) durch Angriffe |
| Grundangriffe | `--class` je Klasse, LMB im Takt: Bollwerk 2 Hiebe + Schildstoss (Gegner fliegt zurueck), Feldscher Fegen/Stoss heilt per Funken den Schwaechsten, Klinge 4er-Kette mit Kreuzhieb, Schuetze schiesst im Laufen, nach 6 Schuessen Pause |
| Angriffs-Animation | je Klasse im Stand und im Sprint: Bollwerk Hiebe ueber die Schildkante, Schildstoss mit Schulter und Schritt; Feldscher Fegen, dann Laternenstoss; Klinge links/rechts/links, Kreuzhieb gekreuzt ueber dem Kopf; Schuetze Gewehr an der Schulter (auch im Laufen), Rueckstoss je Schuss, Dampfpause mit gesenktem Gewehr, V waehrend des Zielens |
| Energie und Tempo | Leiste ENERGIE unter dem Leben: nur V kostet (3 Ausweichsprints am Stueck, dann rot); Angreifen im Lauf/Sprint behaelt das Tempo |
| Klassen und Fähigkeiten | `--class bollwerk|feldscher|klinge|schuetze`, Tasten **1–8** (Leiste in zwei Vierergruppen); Leiste unten zeigt die Abklingzeit (Blende + Sekunden), zu fruehe Taste blinkt rot; keine Kosten |
| Symbole | Leiste unten: jede der 8 Faehigkeiten mit eigenem Symbol in Klassenfarbe (1–4 Messingrahmen, 5–8 Kupfer), scharf bei jeder Fenstergroesse, nicht bereit = grau; **P** zeigt die Symbole klein vor jeder Zeile; `build-check/mm_icons --flat --out symbole.png` zeigt alle 32 |
| Ladungen | z. B. `--class feldscher`, **1** dreimal schnell: Zahl unten rechts 3 → 2 → 1 → 0, zwischen zwei Einsaetzen kurze Sperre (Blende < 1 s); blauer Balken fuellt sich, alle 3 s kommt eine Phiole einzeln zurueck (Slot blinkt hell); bei 0 zeigt die Blende die Zeit bis zur naechsten Ladung; Klinge **1** zweimal = Doppelsprung; Klassenwechsel/Dungeon fuellt alle Ladungen |
| Fähigkeiten 5–8 | `--simulate dungeon` je Klasse: Bollwerk 5 zieht einen Gegner heran (Dampf), 6 auf den ausholenden Kesselkoloss: Kegel verschwindet, „UNTERBROCHEN“, 7 Gruppe nah bekommt den Schutz, 8 springt zum Heiler mit wenig Leben; Feldscher 5 Heilung im Sekundentakt, 6 grüner Ring, 7 Lichtblitz, nahe Gegner taumeln und stehen 2 s still, 8 an einem gefallenen Bot: kniet 0,5 s, Bot steht mit 40 % auf; Klinge 5 Wurf bremst einen Läufer, 7 nach Sägezahn großer Treffer + Heilung, 8 unter einem Drittel Leben deutlich stärker; Schütze 5 steht 0,5 s still, dann harter Treffer, 6 Gegner fliegt zurück, 7 Mörsereinschläge im Kreis (Feuer, Erde, leichtes Wackeln, je Einschlag ein Knall), 8 graue Wolke, Gegner wendet sich zum Tank; Boss (`--simulate boss`) bleibt von 6/7 unbeeindruckt; Gruppenrahmen (**P**) zeigt 8 Fähigkeiten pro Bot |
| Pausemenü | **Esc**: Zeiger frei, Figur steht, Welt läuft weiter; Steuerung zeigt alle Tasten; **Klasse wechseln** tauscht sofort Aussehen, Waffe, Angriff, Fähigkeitenleiste und Leben (Anteil bleibt, Abklingzeiten frei, Energie voll), Position bleibt; ein Bot der gewählten Klasse übernimmt deine alte (Gruppenrahmen links); Spiel beenden schließt |
| Gruppe mit Bots | Standard: allein; **P** zeigt die 10 Plätze, **F** füllt mit Bots auf; `--bots 0..9` |
| Festsitzende NPCs/Gegner | `--npcs 260` an Ecken, Marktstaenden und Hauseingaengen zusehen (niemand laeuft minutenlang gegen eine Wand); Gegner hinter die Stadtmauer locken: nach ein paar Sekunden geben sie auf und laufen heim; in der Unterstadt eine Meute ziehen und zum Eingang rennen: sie laufen durch die Durchgaenge zurueck |
| Bedrohung / Spott | als Klinge viel Schaden machen: Gegner wechseln auf dich, Konstanze (Bollwerk) holt sie per Kesselpfeife zurück |
| Instanz (Dungeon) | Wegmarke im HUD folgen, am Portal **E**; oder direkt `--simulate dungeon` |
| Bosskampf | `--simulate boss`: Telegraphen am Boden ausweichen, ab 50 % kommen Diener |
| Tag/Nacht | `--time 6`, `--time 12`, `--time 19.5`, `--time 23`; im Spiel **T** für Zeitraffer |
| Animation | laufen, sprinten, scharf wenden, abrupt stoppen (Lage, Nachfedern); 10+ s stehen bleiben je Spezies (Leerlauf-Varianten); **Z** ziehen/wegstecken (Hand am Griff, kein Springen der Waffe); Combo im Stand und im Sprint; V in alle 8 Richtungen, direkt danach angreifen; Sprung und Landung |
| Figuren (alle Spezies) | `--showcase all --camera 0,6,4.2` |
| Einzelne Figur / Gesicht | `--showcase 0` … `--showcase 6`, Gesicht mit `--camera 15,-2,0.5` |
| Ton | Schritte, Schwerthiebe, Treffer (realistisch, nicht comichaft, jedes Mal leicht anders); Grundangriff je Klasse eigener Klang (Saebel/Schildstoss, Laternenstab + Funken-Knistern, Hackmesser links/rechts + Doppelhieb, Gewehrschuss + Ventilzischen); Wind leise; jede Klassenfaehigkeit (1-8) mit eigenem Klang, Unterbrechen klingt nach Schildschlag, Sperrfeuer knallt je Einschlag, Klick bzw. Ventil-Klunk bei "nicht bereit"; Gegner-/Boss-Warnung vor Telegraphen; Granate tickt und explodiert; Zielwechsel-Tick, **P** Ratsche; Atmo Welt -> Stadt -> Unterstadt blendet ueber, Hall in der Unterstadt, Ventile zischen nah; **M** stumm („TON AUS“), **+/-** Lautstaerke; `--no-audio`, `--volume 0.5`; `mm_audiorender --out x` |
| Minimap | oben rechts: dreht mit der Kamera, **N** = Norden oben; Stadtstrassen/Gebaeude, roter Punkt fuer nahe Feinde, Gruppe am Rand; in der Tiefe (`--simulate dungeon`) Raeume erscheinen beim Betreten |
| Qualitätsstufen | `--quality potato|low|medium|high|ultra` oder **F2** im Spiel, Kosten mit **F3** |

Nützliche Schalter: `--teleport x,z` (Startpunkt), `--camera yaw,pitch,abstand`, `--size 1920x1080`,
`--no-hud`, `--no-vsync`, `--gl-debug` (GL-Fehler ausgeben), `--profile`, `--help`.

## 4. Automatisch prüfen

| Befehl | Zweck |
|---|---|
| `tools/check.sh` | Build + Unit-Tests + Render-Smoke-Test (Pflicht vor jedem Commit) |
| `tools/check.sh --static` | ohne GPU: Build + Unit-Tests + cppcheck + alle Shader auf llvmpipe gebaut und mit glslangValidator geprüft (Gate für Agenten, parallel in mehreren Worktrees nutzbar) |
| `tools/screenshots.sh build/shots` | 5 feste Szenen als PNG + GPU-Zeiten pro Pass |
| `MM_BENCH_SIZE=1920x1080 tools/bench.sh potato` | GPU-Zeit pro Szene; Ziel auf der RTX 4070 Super ≤ ~7 ms (≈ 16,7 ms auf einer RTX 2060) |
| `tools/bench.sh` | alle Stufen × Szenen |
| `build-check/mm_stuckprobe` | ohne GPU: wer bleibt haengen? Stadtvolk (Tag, Abend, Kampf) und Gegner (Stadtmauer, Unterstadt-Leine) je 180 s, Liste mit Ort und Grund; `--scenario <name>`, `--seed`, `--threshold`, `--trace <npc-id>` |

`--static` im Detail:

- **cppcheck** (`~/.local/bin/cppcheck`): nur Befunde, die nicht in `tools/cppcheck-baseline.txt` stehen,
  lassen den Check scheitern. Absichtliche Fälle mit `// cppcheck-suppress <id>` in der Zeile darüber
  markieren; nach dem Beheben alter Befunde die Liste neu schreiben:
  `MM_CPPCHECK_BASELINE=1 tools/check.sh --static`.
- **Shader**: `mmairpg --dump-shaders <verz.>` baut alle Shaderprogramme auf Mesas CPU-Renderer
  (llvmpipe, nie die Grafikkarte), schreibt jede Stufe als Datei und beendet sich vor dem ersten Frame.
  Ein Compiler- oder Linkfehler von Mesa lässt den Check scheitern; danach prüft `glslangValidator`
  jedes Programm als GLSL 4.50 mit verlinkten Stufen (passen Vertex-Ausgaben und Fragment-Eingaben?).
  Die Ausgaben liegen in `build-check/shaders/`.
- Fehlt ein Werkzeug, GLFW oder ein Display, meldet das Skript `skip: …` statt zu scheitern.
- Es beweist nur, dass alles kompiliert; wie die Bilder aussehen, zeigt erst ein Spieltest.

Ein einzelnes Standbild ohne Fenster-Interaktion:

```bash
. tools/gpu-env.sh
./build-check/mmairpg --seed 1337 --frames 90 --no-hud --time 17.5 \
    --camera 120,10,5 --screenshot /tmp/bild.png
```

## 5. Neue Arbeitsstände (Feature-Branches)

Laufende Arbeit liegt in eigenen Worktrees neben dem Repo, jeweils mit eigenem Build in `build-check/`.
Bauen mit `tools/check.sh` im jeweiligen Ordner (erster Lauf: einige Minuten), dann starten:

| Branch / Ordner | Neu | Testen |
|---|---|---|
| `feat/hair-cards` / `../MMAIRPG-hair` | echte Haarsträhnen (MakeHuman-Frisuren), Glanz entlang der Strähnen | `--showcase all --camera 0,6,4.2`, Gesichter `--showcase 1 --camera 15,-2,0.5` |
| `feat/surface-detail` / `../MMAIRPG-surface` | Reliefkarten: Hautporen, Stoffgewebe, Leder, gebürstetes Metall, Nieten | Nahaufnahme `--showcase 1 --camera 5,-2,0.32 --size 1000x800`, flaches Licht `--time 18` |
| `feat/gaslight` / `../MMAIRPG-gaslight` | Gaslaternen (viele Punktlichter auf der GPU), Dunst, Dampfsäulen, Nässe | `--lights-demo --time 22.5`, Kohlebecken im Dungeon `--simulate dungeon --time 22` |
| `feat/classes` / `../MMAIRPG-classes` | vier Klassen mit je 4 Fähigkeiten (1–4), Bedrohung/Spott, 5er-Gruppe mit Bots, Gegnerstärke nach Gruppengröße | `--class bollwerk --bots 2`, `--party-size 1 --simulate dungeon`, im Spiel **P** (F/X) |
| `feat/minimap` / `../MMAIRPG-minimap` | runde Minimap oben rechts (Messingrand, Vermessungsblatt mit Stadt, Unterstadt mit Nebel des Krieges), **N** schaltet Norden oben | `./start.sh` bzw. `--simulate dungeon`; Instanz-Panel steht unter der Karte |
| `feat/armor-bodies` / `../MMAIRPG-armor` | Ruestung mit Abstand und Dicke (Platten, Nieten, Messingraender), drapierter Stoff, Klassenfiguren nach der Konzeptzeichnung | Aufstellung `--showcase all --camera 0,6,4.2`, Bollwerk `--showcase 1`, Gesicht `--showcase 0 --camera 15,-2,0.5`, Platten in Bewegung `--simulate boss` |
| Integrationsstand `feat/steam-world` / `../MMAIRPG-integrate` | alles zusammen: Dampfstadt, Unterstadt, Stadtbewohner, Gaslicht, Klassen/Steuerung, Haare, hochaufgelöste Texturen | `./start.sh` |

Während Agenten in einem Worktree arbeiten, dort bitte nur starten, nicht bauen oder committen.

## 6. Probleme

| Symptom | Ursache / Lösung |
|---|---|
| sehr langsam, `OpenGL: ... llvmpipe` | `. tools/gpu-env.sh` vergessen |
| `Hinweis: keine Hautdetails` / fehlende Haare | `assets/human/*.dds` fehlen; Repo vollständig auschecken (Git LFS ist nicht nötig) |
| `[GL FEHLER] ...` in der Ausgabe | Treiber-/Shaderfehler: mit `--gl-debug` reproduzieren und melden |
| Vollbild zeigt noch Fensterrahmen / ist verschoben (WSL) | Startzeile `Fenster: Plattform ...` pruefen; der Reihe nach probieren: `MM_FULLSCREEN=borderless MM_GLFW_PLATFORM=wayland`, `MM_FULLSCREEN=exclusive MM_GLFW_PLATFORM=x11`, `MM_FULLSCREEN=exclusive MM_GLFW_PLATFORM=wayland` (jeweils vor `./build-check/mmairpg --fullscreen`) |
| Kamera dreht sich mit rechter Maustaste nicht | `MM_MOUSE_LOOK=soft` bzw. `lock` probieren |
| Build bricht mit Warnung ab | `-Werror` ist Absicht; Warnung beheben, nicht abschalten |
