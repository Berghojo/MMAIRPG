# Figuren-Pipeline: vom Code-Sculpting zu messbarer Konzepttreue

Die Pilotrunde mit dem Schuetzen-Paar (Archetypen Hero / Gunslinger) hat gezeigt, dass Reglertuning und
Shader-Tricks die Figuren nicht an die Concept Arts (`classes_lineup_ingame.png`, `classes_turnaround.png`)
heranbringen. Dieses Dokument haelt fest, warum, und plant die Werkzeuge, mit denen es gehen soll.
Skelett, Animationen, Gameplay und das Ausruestungs-/Erscheinungssystem bleiben unveraendert.

## Befund: warum die Figuren nicht wie das Konzept aussehen

| # | Problem | Bei uns | So loest man es in der Praxis |
|---|---------|---------|-------------------------------|
| 1 | Formen werden in Zahlen geschrieben | SDF-Formen mit Koordinaten in `sculpt_outfit.cpp`, beurteilt an 600x800-Bildern aus dem Software-Renderer, jede Iteration = Build + Render | DCC-Werkzeuge (Blender, ZBrush, Marvelous Designer, Substance) mit Echtzeit-Viewport; die Engine importiert nur |
| 2 | Feindetail fehlt | Kleidung ohne UVs (nur triplanare Kacheln), Haut nur mit Foto-Falten; der MakeHuman-Koerper hat kaum Muskelrelief in der Geometrie (gemessen: Kruemmung zeigt die Furchen nicht) | High-Poly-Sculpt -> Low-Poly mit UVs -> Bake von Normal-, AO-, Kruemmungs-Maps; Texturierung mit Kantenabrieb aus Kruemmung, Schmutz aus Kavitaeten |
| 3 | Weiche, facettierte Kanten | Surface Nets runden harte Kanten ab, Ruestung wirkt klumpig, duenne Teile falten sich zu Loechern | Hard-Surface-Modellierung mit Fasen und gewichteten Normalen, oder SDF mit scharfkantigem Meshing plus Bake |
| 4 | Realistischer Durchschnittskoerper | MakeHuman: realistisch, mittelfein, nur Makro-Morphs | stilisierter Basiskoerper je Geschlecht mit festen UVs und Skelett, Muskel-Normal-Maps nach Muskel-/Gewichtsregler eingeblendet |
| 5 | Licht macht die Figuren flach | im Schatten und Gegenlicht fast schwarz, flaches Umgebungslicht nimmt die Form | Figurenlicht (Rand- und Fuelllicht nur fuer Figuren), Kontaktschatten, Grading; das Konzept ist eine Beauty-Beleuchtung |
| 6 | Kein messbares Ziel | Vergleich nach Augenmass, Concept Art selbst vorne/hinten inkonsistent | abgenommenes Turnaround-Blatt mit Materialangaben, Paintovers, Gegenueberstellung bei gleicher Kamera; automatisch: Silhouetten-Ueberdeckung, Proportionsprofil, Palette, Kontrast |
| 7 | Menge: 8 Figuren x Ausruestung x Koerperregler | Anpassung an den Koerper loest der Sculptor gut (`Shape::Field` umhuellt den Koerper) | modulare Teile gegen einen Basiskoerper, Wrap-Deformer fuer gemorphte Koerper, gemeinsame Materialbibliothek, automatische LODs |

## Plan

### Phase 0: messbar machen (zuerst)

1. **Vergleichsstand** `tools/concept_compare.py` (+ `tools/concept_compare.sh` fuer die Renders):
   - Zielliste `docs/concept/targets.json`: je Figur Konzeptbild, Ausschnitt, Look/Archetyp, Kamera.
   - Spielbild derselben Figur bei passender Kamera; Figurenmaske aus dem Differenzbild zu einem Render ohne
     Figur (deterministische Szene, kein Engine-Eingriff noetig).
   - Konzeptmaske einmalig erzeugt und als PNG eingecheckt (`docs/concept/masks/`).
   - Kennzahlen (JSON + Textzusammenfassung): Silhouetten-IoU nach Hoehennormierung, Breitenprofil ueber die
     Hoehe (Schulter/Taille/Huefte/Knie relativ zur Koerperhoehe), dominante Farben (Lab-Abstand),
     Helligkeit und Kontrast der Figur, Detaildichte (Gradientenenergie in der Maske).
   - Vergleichsblatt: Konzept | Spiel | Silhouetten-Ueberlagerung | Breitenprofile, dazu Front/Seite/Ruecken.
2. **Figurenlicht** im Renderer: Rand- und Fuelllicht, das nur dynamische Figuren trifft (kameraabhaengig,
   Staerke nach Umgebungshelligkeit), damit Figuren in Schatten und Gegenlicht ihre Form behalten. Vorher/
   nachher mit dem Vergleichsstand gemessen (Helligkeit, Kontrast, Detaildichte).

Abnahme: ein Befehl erzeugt Blatt + Kennzahlen fuer das Schuetzen-Paar; die Kennzahlen bewegen sich bei
Aenderungen sichtbar und in die erwartete Richtung.

### Phase 1: Blender als Asset-Werkzeug (Pilot: Gewehr und Schulterplatten des Schuetzen)

- Blender headless ueber `bpy` (PyPI), ein Python-Skript pro Teil unter `tools/blender/`: Modellierung mit
  Fasen/Subdivision, UV-Abwicklung, Bake von Normal-, AO- und Kruemmungs-Maps aus der High-Poly-Version.
- Export in ein eigenes Binaerformat (wie `makehuman.mhb`) oder glTF; Engine-Import starrer und geskinnter
  Teile mit eigener Texturebene (Erweiterung der Figuren-Arrays, Bindungen 12-14).
- Weiche Kleidung (Maentel) bleibt vorerst im Sculptor: dort ist die Anpassung an den Koerper seine Staerke.
- Abnahme: Pilot-Teile im Vergleichsstand messbar naeher am Konzept, Bench (Potato, 1080p) im Budget.

### Phase 2: stilisierter Koerper (Muskeln)

- Muskelrelief als Normal-Map in den UVs des MakeHuman-Koerpers, als zusaetzliche Ebenen in
  `skin_normal.dds` (weiblich, maennlich), pro Figur nach Muskel- und Gewichtsregler eingeblendet
  (`DynamicInstance`, `DynGpu::surface.w`), damit ein beleibter Stadtbewohner kein Sixpack bekommt.
- Prototyp vorhanden: `tools/muscle_relief/` (analytisches Hoehenfeld pro Region, per Pixel ausgewertet,
  Vorschau `docs/concept/pilot/muskelrelief_prototyp.jpg`). Er liest sich als Muskulatur, wirkt aber noch wie ein
  Anatomie-Schema (gerade Balken); besser: Displacement-Sculpt in Blender auf dem Basismesh (gleiche UVs, also
  direkt einsetzbar), der Prototyp liefert die Grundformen.
- Die Pilotregler (Hero: Muskel 1.0 / Gewicht 0.3, Gunslinger: 0.78 / 0.03) sind bereits gesetzt.

### Phase 3 (optional): KI-Bild-zu-3D fuer Waffen und Requisiten

- Kandidaten: TRELLIS (MIT-Lizenz); Hunyuan3D schliesst per Lizenz die EU, UK und Suedkorea aus.
- Braucht eine CUDA-GPU (laeuft auf dem Entwicklungsrechner, nicht im Cloud-Container).
- Ergebnis ist ein verschmolzenes Mesh mit unsauberer Topologie: Aufraeumen, Dezimieren, UVs, Zerlegen in Teile.
  Gut zum Blocken und fuer starre Teile, kaum fuer verformbare Kleidung.

## Offene Risiken

- Auch skriptgesteuertes Blender erreicht die Ornamentdichte des Konzepts vielleicht nicht; Fasen, Bakes und
  echte UV-Texturen heben die Obergrenze deutlich, den Rest leisten nur generierte Meshes, gekaufte Pakete oder
  ein Mensch.
- Concept Art ist KI-generiert und nicht in sich konsistent; ein abgenommenes Turnaround-Blatt pro Figur ist
  die eigentliche Vorgabe.
