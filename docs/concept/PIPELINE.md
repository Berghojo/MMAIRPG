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

**Stand Vergleichsstand (umgesetzt):**

- Ziel ist das Klassenblatt `classes_turnaround_all.png`: alle acht Klassenfiguren (Schuetze, Bollwerk, Feldscher,
  Klinge, je maennlich und weiblich) in A-Pose von vorne, links, hinten und rechts, ohne Waffen. Die Reihe
  "Aetheria" hat noch keine Spielfigur. `targets.json` listet die 32 Ansichten (`seite_l` = Kamera 90 Grad, die Figur
  blickt nach links; `seite_r` = 270 Grad).
- `tools/concept_compare.sh [outdir]` (Standard `build/concept`; `MM_CONCEPT_BUILD=build-check` nimmt einen
  vorhandenen Build) rendert jede Ansicht im neutralen Fotostudio (`--studio`) in der Pose des Blatts
  (`--turnaround`: Arme 43 Grad abgespreizt, Waffen ausgeblendet, Ausruestung und Tornister bleiben) und einmal das
  leere Studio (`--ohne-figur`, der Hintergrund ist fuer jede Kamera gleich); die Figurenmaske ist die Differenz.
  32 Ansichten dauern auf llvmpipe rund 10 Minuten.
- Studio: einfarbiger Hintergrund wie das Klassenblatt, kein Gelaende, keine Stadt, kein Wasser, Dampf, Nebel,
  Gaslicht, Bloom oder SSAO; Hauptlicht fest von vorne links oben relativ zur Kamera (jede Ansicht gleich
  beleuchtet), graues Himmelslicht ohne Blaustich, feste Belichtung 0.25 (`--belichtung` aendert sie). Die Figur wirft
  nur auf sich selbst Schatten. Ein Lauf ist rund 2.4x schneller als in der Stadt.
- `python3 -I tools/concept_compare.py masks docs/concept/targets.json` schneidet die Konzeptfiguren neu aus
  (Hintergrundmodell + Bodenschatten-Schnitt; ein `polygon` im Ziel ersetzt das bei belebtem Hintergrund) und schreibt
  `docs/concept/masks/masks_review.png` zur Sichtkontrolle. Nur noetig, wenn sich Ziele aendern.
- Kennzahlen lesen: IoU/Profil = Silhouette und Proportionen (Spiel = blau, Konzept = rot), `lightness`,
  `contrast` (L*-Mittel und -Streuung in der Figur), `chroma`, `detail` (mittlerer L*-Gradient im Inneren:
  Ornament-/Reliefdichte). Die Figuren im Blatt sind nur rund 195 px hoch: ihr Detailwert ist eine Untergrenze.

Ausgangswerte (Studio, llvmpipe, 800x1200, Mittel der vier Ansichten, Konzept / Spiel):

| Figur | IoU | Profilfehler | Palette dE | Helligkeit | Kontrast | Detail |
|-------|-----|--------------|------------|------------|----------|--------|
| Schuetze | 0.74 | 0.052 | 8.7 | 23.5 / 13.2 | 15.7 / 10.7 | 4.8 / 1.8 |
| Schuetzin | 0.62 | 0.080 | 8.1 | 27.0 / 19.3 | 19.8 / 17.4 | 5.3 / 3.3 |
| Bollwerk | 0.60 | 0.129 | 6.7 | 27.4 / 21.9 | 18.9 / 17.1 | 5.7 / 4.1 |
| Bollwerk-Kriegerin | 0.54 | 0.125 | 8.0 | 27.3 / 22.9 | 20.2 / 18.7 | 5.4 / 4.3 |
| Feldscher | 0.76 | 0.054 | 10.7 | 33.9 / 36.1 | 22.6 / 17.0 | 6.1 / 2.2 |
| Feldscherin | 0.57 | 0.096 | 16.0 | 34.5 / 83.2 | 22.7 / 21.9 | 5.9 / 3.3 |
| Klinge-Kaempfer | 0.63 | 0.079 | 6.8 | 23.3 / 15.7 | 16.4 / 14.1 | 5.5 / 3.3 |
| Klinge | 0.56 | 0.077 | 7.6 | 25.7 / 24.2 | 18.8 / 19.5 | 5.3 / 3.6 |

Befund: Silhouette und Proportionen von Schuetze und Feldscher stimmen schon gut, die Frauen und der Bollwerk
weniger (Bollwerk: breite Mantelschleppe und Schulterplatten im Konzept). Alle Spielfiguren sind dunkler und
kontraermer als das Konzept (Helligkeit 13 statt 24 beim Schuetzen: Albedo von Mantel und Leder), die
Detaildichte liegt bei 40-80 %. Die Feldscherin weicht im Entwurf ab: im Blatt traegt sie dunkle Ruestung mit
elfenbeinfarbenen Bahnen, im Spiel einen hellen Feldmantel (Helligkeit 83 statt 35).
Schuetze, Runde 1 (nur Gegenstaende, Koerper getrennt): der Mantel ist der neue Gegenstand
`BESCHLAGENER STAUBMANTEL` mit Rueckenschlitz (`TV_BACK_VENT`), rotem Latz (`TV_TABARD`) und gekreuzten Gurten vorn
und hinten (`TV_CROSS_HARNESS`), dazu `GERUNDETE SCHULTERPLATTEN` (`SV_ROUNDED`: vier Lamellen, ohne Dorn und Grat),
ochsenblutfarbenes Leder (Stoffpalette 16), dunkle Brillenglaeser am Hut, kein Kessel. Mittel der vier Ansichten:
IoU 0.74, Profil 0.055, Palette dE 8.5, Helligkeit 23.5 / 16.4, Kontrast 15.7 / 10.3, Detail 4.8 / 2.0
(Vorderansicht IoU 0.68 statt 0.71: die Beine zeigen sich jetzt im offenen Mantel, Seiten und Ruecken 0.74-0.78 statt
0.74-0.75; Bild `pilot/schuetze_runde1.jpg`). Schnitte und Gurte sind `nearOnly()`: die Fern-Huelle (LOD 2) bleibt ein
geschlossener Mantel im Budget.

Koerperblatt `schuetze_body_slots.png` (Koerper und Ruestungsplaetze des Schuetzen): die Ziele `schuetze_koerper_m`
und `schuetze_koerper_w` vergleichen den nackten Koerper (`--nackt`: Showcase-Figuren ohne Ausruestung, nur
Unterwaesche) mit den vier Koerperansichten des Blatts. Das Blatt hat pro Ansicht eine eigene Haltung, darum tragen
die Ansichten eigene Startargumente (`args` im Ziel oder in der Ansicht, an den Renderaufruf angehaengt):
`--armwinkel <grad>` (Arme abgespreizt, Standard 43) und `--beinwinkel <grad>` (Beine gespreizt, Standard 2.9).
`close` schliesst die Konzeptmaske um so viele Pixel, ohne Loecher zwischen den Beinen zu fuellen (die dunkle
Unterhose verschwindet sonst im dunklen Hintergrund). Regler danach: Hero Gewicht 0.3, Taille 0.2, Schultern, Brust
und Beine 1.0; Gunslinger Gewicht 0.12, Huefte 0.65, Brust 1.0, Beine 0.55. IoU vorne/links/hinten/rechts vorher
(43 Grad, alte Regler) und nachher: Mann 0.58/0.60/0.66/0.73 -> 0.73/0.60/0.73/0.74, Frau 0.55/0.58/0.48/0.67 ->
0.71/0.58/0.59/0.69. Die Seitenansichten begrenzt die Haltung im Blatt (leicht vorgebeugt), nicht der Koerper.

Die Ruestungsplaetze des Blatts sind eigene Gegenstaende (tauschbar, Mann und Frau aus denselben Bausteinen):
Kopf `IT_GUNNER_HAT` / `IT_MASKED_GUNNER_HAT` (Glockenkrone mit Spitze, Grat, Hoernern, Nietenband und Schmuckstein;
`HV_FACE_MASK` setzt die Gesichtsmaske, die den Bart verdeckt), Schultern `IT_CRESTED_PAULDRONS` (`SV_CRESTED`:
Lamellen mit spitzem Unterrand und Kamm), Koerper `IT_GUNNER_JACKET` und `IT_GUNNER_BODICE` (Kreuzgurt, Tassetten,
hoher Kragen; `TV_PLUNGE` = tiefer Ausschnitt), Beine `IT_PLATED_TROUSERS` und `IT_GARTER_GREAVES` (`LV_GARTERS`:
Oberschenkel frei, Schenkelplatten an Strumpfbaendern), Schuhe `IT_GUNNER_BOOTS`, Ruecken `IT_QUIVER` (SDF-Lagen,
damit das Gewehr aussen darueber haengt). Metall ist geschwaerzte Bronze (Palette 6), Kanten Kupfer. Gegen die alte
Klassen-Drehansicht (Staubmantel) sinkt die IoU erwartungsgemaess: Mann 0.71/0.74/0.76/0.76 -> 0.60/0.60/0.64/0.60,
Frau 0.61/0.64/0.57/0.67 -> 0.57/0.61/0.50/0.63; die Ziele `schuetze_m`/`schuetze_w` zeigen den Mantel, nicht das
neue Blatt.

Das Figurenlicht fuer die Spielwelt (Punkt 2) wird in der Stadt gemessen, nicht im Studio: das Studio bleibt
neutral, damit es Modell und Material vergleicht und nicht die Beleuchtung.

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
- Die Pilotregler (Hero: Muskel 1.0 / Gewicht 0.3, Gunslinger: 0.78 / 0.12) sind bereits gesetzt.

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
