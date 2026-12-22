# Offene Arbeit (Stand 2026-12-22)

Sammelliste ueber alle Zweige. Details stehen in den verlinkten Dokumenten; erledigte Punkte fliegen raus.
Verlauf und Stand der Arbeitsstraenge: `docs/STREAMS.md`.

## Zuerst: auf echter GPU pruefen

Seit dem 2026-12-19 ist viel Darstellung dazugekommen, die im Cloud-Container nicht zu beurteilen ist:

- **Leistung:** `MM_BENCH_SIZE=1920x1080 tools/bench.sh potato` (Ziel auf der RTX 4070 Super <= ~7 ms). Neue Kosten: SSR,
  GTAO, 7-stufiger Bloom, 16-Tap-PCF, doppelt so dichte Bezirke, 1000 statt 600 Stadtbewohner.
- **Bildstil F "Aetherhaven"** ist jetzt Standard (`Options::artStyle = 5`, nur auf llvmpipe beurteilt): auf der GPU bei Tag,
  Abend und Nacht ansehen, mit A-E vergleichen (F4) und die Kosten von Malfilter und Konturen messen.
- **Tueren** (E, Bots und Stadtbewohner oeffnen selbst): Schwung, Kollision und Kamera im Durchgang ansehen.
- **Dampfflug:** Kameraabstand, Blickfeld, Nickbereich und Pose beim Start, Steigen und Landen.
- **Animation:** Anfahr-/Anhalte-Clips, Angriffsketten und jede Faehigkeit im Spiel (Timing, Fuesse, Gewehrhaltung).
- **Foto-Scans** in der Unterstadt und an Figuren (Uebergang Ziegel/Beton, Korrosion, Stoffe aus der Ferne) und das
  VRAM-Budget auf Potato.

## Figuren nach Concept Art (docs/concept/PIPELINE.md, HANDOFF.md)

- **Tassetten und Mantelkragen** von Hand modellieren (Kleidungs-Pipeline, siehe STREAMS.md); heute aus Code
  (`armour_hips.cpp`).
- Stand 2026-12-22 (`tools/concept_compare.sh`, Maenner, IoU im Mittel ueber 4 Ansichten): Schuetze 0.70, Bollwerk 0.72,
  Feldscher 0.70, Klinge 0.70. Die Vorderansichten sind am schwaechsten (0.57 bis 0.65): Ruestungshandschuhe,
  Beinschienen und Schulterstuecke tragen im Konzept weiter auf. Metall ist noch zu dunkel (Helligkeit ~15 statt ~27).
- **Helden zeigen die handmodellierte Kleidung** (`.mmm`), nicht mehr `heroes_deep/<klasse>_{m,f}.glb`; diese Koerper
  gibt es nur noch als `--ruestung alt|legendaer`. Die ungenutzten Standard-GLBs koennen weg, wenn das so bleibt.
- **Umhang des Bollwerks** in Bewegung ansehen (Laufen, Angriffe, Schild auf dem Ruecken).
- Noch zu pruefen (zuletzt 2026-11-25 beurteilt): Kontrast im Studio niedriger als im Konzept, Lippenfarbe der Frau,
  Haar wirkt von vorn wie eine enge Kappe, Kragenrest unter dem Helm, Tassetten und Halsberge in tiefen Posen.
- Koerper-/Ruestungsblaetter wie beim Schuetzen fuer Bollwerk, Feldscher und Klinge.
- Die Reihe "Aetheria" im Klassenblatt hat noch keine Spielfigur.

## Welt und Spiel

- **Stadtbild nach `docs/concept/city_aetherhaven.png`:** die Innenstadt hat Koenigsdom und Kuppelpalast
  (`tools/blender/landmarks/`, Baukasten `mm_landmark.py`), Abendhimmel und Dunst. Offen: abwechslungsreichere
  Haeuser um das Zentrum, Dunst und Wahrzeichen dieser Groesse in den anderen fuenf Bezirken und in Atoxic.
- **Haeuser** detaillierter, mit eigener LOD-Kette je Modul.
- **Reaktor-Raid:** Blockout-Optik der Reaktorteile durch echte Modelle ersetzen, Balancing der drei Bosse.
- **Charakter-Editor:** das Heldenmenue wechselt Ruestung und Teilefarben; Koerper, Gesicht, Haare, Spezies und
  Prothesen fehlen. Prothesen-Werte (`augmentStats`) wirken noch nicht in der Simulation.
- **Netzwerk:** Transport und Server auf Basis von `game/sim`.

## Werkzeuge und Doku

- Ohne GPU sind Bilder nur auf llvmpipe geprueft; Bench und Sichtpruefung auf dem Entwicklungsrechner nachholen.
- README beschreibt noch den alten 300-m-Startbezirk und rund 260 Stadtbewohner; `docs/KARTEN.md` nennt noch
  1.800 x 1.800 m und 26.390 Gebaeude (heute 3.600 x 3.600 m und rund 76.000).
- Alte Zweige: `playtest`, `feat/visual-world`, `feat/model-armour` und `feat/model-characters` sind vollstaendig in
  `master` enthalten. `feat/steam-world` und `ccr-15f561e9-scco3s` haben noch Commits, die so nicht in `master` stehen:
  vor dem Loeschen gegenpruefen.
