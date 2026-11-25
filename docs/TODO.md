# Offene Arbeit (Stand 2026-11-25)

Sammelliste ueber alle Zweige. Details stehen in den verlinkten Dokumenten; erledigte Punkte fliegen raus.

## Arbeitsstraenge (frueher pausierte WIP-Zweige)

Alle vier Straenge sind in `playtest` zusammengefuehrt (Gate gruen inkl. Shader auf llvmpipe, 287 Tests). Offen ist,
was nur auf echter GPU oder im Spiel zu beurteilen ist:

| Strang | Offen |
|--------|-------|
| Kunststil (`feat/art-direction`) | Vergleich der Presets B-D in der Stadt auf echter GPU, Kosten von Outline/Painterly messen (`tools/bench.sh potato`), Entscheidung fuer einen Stil |
| Foto-Scans (`feat/scan-materials`) | Scans laden und backen (`tools/fetch_textures.py all --sets character,undercity`), in der Unterstadt und an Figuren pruefen (Gewoelbe-Uebergang Ziegel/Beton, Korrosion an Eisen, Stoffe aus der Ferne), `CHARACTER_SCAN` abstimmen; VRAM-Budget Potato mit dem Unterstadt-Satz pruefen. DYNAMIC_FS nutzt jetzt 16 Sampler (GL-Minimum): ein weiterer braucht Zusammenlegen |
| Faehigkeitsanimationen (`feat/skill-anims`) | jede Faehigkeit im Spiel ansehen (Timing, Fuesse, Gewehrhaltung), Klingen-Sprung und Kreiselhieb in Bewegung pruefen |
| Reaktor-Raid (`feat/reactor-raid`) | HUD fuer zehn Plaetze in zwei Gruppen, Strahlungsanzeige, Raid-Banner (`run.banner`), Hinweis "E" an Entlueftungen (`purgeVentNear`); Minimap und Zielanzeige je Begegnung (`run.encounter`) statt ein Boss; fliehende Bots meiden angekuendigte Plattformen noch nicht (`escapeSegment`); Folgepositionen der Bots fuer zehn Plaetze (`bots.cpp`, Slots teilen sich Plaetze); Blockout-Optik der Reaktorteile durch echte Modelle ersetzen (Konzeptbild `raid_atoxic_reaktor.png` fehlt noch im Repo); Balancing der drei Bosse |

Aufgegeben: `feat/class-models` (Klingenprofil-Helfer, ersetzt durch `game/content/weapons.cpp`), `feat/district-maps`
(laut eigenem Commit ueberholt), `wip/fullscreen-draft` (ersetzt durch 4993f4c). `feat/makehuman-bodies`,
`feat/steam-world` und die `ccr-*`-Zweige sind vollstaendig in `playtest` enthalten. `feat/characters`,
`feat/first-dungeon`, `feat/baked-textures`, `feat/steam-editor` und `chore/agentic-workflow` haben eigene Commits,
deren Inhalt `playtest` offenbar in anderer Form (Squash) enthaelt: vor dem Loeschen kurz gegenpruefen.

## Figuren nach Concept Art (docs/concept/PIPELINE.md, HANDOFF.md)

- **Muskelrelief (Phase 2)**: der Prototyp `tools/muscle_relief/` als Normal-Map backen (Hoehenfeld je Texel in den
  Koerper-UVs, Normale im Tangentenrahmen von `perturb()` des DYNAMIC_FS), eigenes Array `muscle_normal.dds` (1024^2,
  BC5, weiblich + maennlich), pro Figur nach Muskel- und Gewichtsregler eingeblendet (`DynamicInstance`, `surface.w`).
  Formen weicher und weniger schematisch als im Prototyp; Ziel ist das Koerperblatt `schuetze_body_slots.png`
  (Bauchmuskeln, Brust, Oberschenkel), Kennzahl `detail` in `tools/concept_compare.sh`.
- Unterwaesche der nackten Figuren (`--nackt`) zeigt fleckiges Rot/Schwarz statt schlichter dunkler Shorts / Bikini.
- Koerper-/Ruestungsblaetter wie beim Schuetzen fuer Bollwerk, Feldscher und Klinge (bisher nur Schuetze).
- Feldscherin weicht vom Entwurf ab (Blatt: dunkle Ruestung mit Elfenbeinbahnen, Spiel: heller Feldmantel).
- Die Reihe "Aetheria" im Klassenblatt hat noch keine Spielfigur.
- Phase 0 Punkt 2: Figurenlicht (Rand- und Fuelllicht nur fuer Figuren) in der Stadt messen.
- Phase 1: Blender-Pilot fuer Gewehr und Schulterplatten (Fasen, UVs, gebackene Maps).
- Detail (#14): Kniekacheln noch kantig; Feldscherin-Fuesse wirken nackt; Kragenrest unter dem Helm hinten;
  Tassetten und Halsberge in tiefen Ausfallschritten und Kopfdrehungen pruefen.

## Welt und Spiel (HANDOFF.md, Anfragen #3-#13)

- #3 Rendering-Ausbau offen.
- #5 Begehbare Hausinnenraeume: Planung fertig (`interior.*`), Rendering fehlt (`HOUSES_WALKABLE=false`).
- #6 Keine offene Welt: Karten ueber Aufzuege verbunden (versteckte Ladebildschirme) - nur Entwurf.
- #7 Riesige terrassierte Stadt auf einem Plateau (Terrassen brauchen C++/GLSL-Gleichheit von `plateau`, Rampen).
- #8 Riesiger Dampfroboter, der durch die Stadt patrouilliert.
- #11 NPCs: geseedete parametrische Kleidungs-/Ruestungsteile.
- #13 Editor-UI fuer Teilefarben (es gibt noch keinen Figureneditor).

## Werkzeuge

- Ohne GPU im Cloud-Container sind Bilder nur auf llvmpipe geprueft; Bench und Sichtpruefung auf dem
  Entwicklungsrechner (RTX 4070 Super) nachholen.
