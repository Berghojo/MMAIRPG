# Offene Arbeit (Stand 2026-12-22)

Sammelliste ueber alle Zweige. Details stehen in den verlinkten Dokumenten; erledigte Punkte fliegen raus.
Verlauf und Stand der Arbeitsstraenge: `docs/STREAMS.md`.

## Zuerst: auf echter GPU pruefen

Seit dem 2026-12-19 ist viel Darstellung dazugekommen, die im Cloud-Container nicht zu beurteilen ist:

- **Leistung:** `MM_BENCH_SIZE=1920x1080 tools/bench.sh potato` (Ziel auf der RTX 4070 Super <= ~7 ms). Neue Kosten: SSR,
  GTAO, 7-stufiger Bloom, 16-Tap-PCF, doppelt so dichte Bezirke, 1000 statt 600 Stadtbewohner.
- **Bildstil E "Cyberpunk Overdrive"** ist jetzt Standard (`Options::artStyle = 4`): mit A-D vergleichen (F4) und einen
  Stil festlegen. Die Hilfe zu `--kunststil`, README und TESTEN nennen noch A-D mit A als Standard.
- **Tueren** (E, Bots und Stadtbewohner oeffnen selbst): Schwung, Kollision und Kamera im Durchgang ansehen.
- **Dampfflug:** Kameraabstand, Blickfeld, Nickbereich und Pose beim Start, Steigen und Landen.
- **Animation:** Anfahr-/Anhalte-Clips, Angriffsketten und jede Faehigkeit im Spiel (Timing, Fuesse, Gewehrhaltung).
- **Foto-Scans** in der Unterstadt und an Figuren (Uebergang Ziegel/Beton, Korrosion, Stoffe aus der Ferne) und das
  VRAM-Budget auf Potato.

## Figuren nach Concept Art (docs/concept/PIPELINE.md, HANDOFF.md)

- **Tassetten und Mantelkragen** von Hand modellieren (Kleidungs-Pipeline, siehe STREAMS.md); heute aus Code
  (`armour_hips.cpp`).
- `tools/concept_compare.sh` neu laufen lassen: die Kennzahlen sind aelter als die letzten Ruestungs-, Kleidungs- und
  Shader-Aenderungen.
- Noch zu pruefen (zuletzt 2026-11-25 beurteilt): Kontrast im Studio niedriger als im Konzept, Lippenfarbe der Frau,
  Haar wirkt von vorn wie eine enge Kappe, Kragenrest unter dem Helm, Tassetten und Halsberge in tiefen Posen.
- Koerper-/Ruestungsblaetter wie beim Schuetzen fuer Bollwerk, Feldscher und Klinge.
- Die Reihe "Aetheria" im Klassenblatt hat noch keine Spielfigur.

## Welt und Spiel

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
