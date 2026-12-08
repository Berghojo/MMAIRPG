# Figuren-Pipeline: vom Code-Sculpting zu messbarer Konzepttreue

Die Pilotrunde mit dem Schuetzen-Paar (Archetypen Hero / Gunslinger) hat gezeigt, dass Reglertuning und
Shader-Tricks die Figuren nicht an die Concept Arts (`classes_lineup_ingame.png`, `classes_turnaround_all.png`)
heranbringen. Dieses Dokument haelt fest, warum, und plant die Werkzeuge, mit denen es gehen soll.
Skelett, Animationen, Gameplay und das Ausruestungs-/Erscheinungssystem bleiben unveraendert.

## Richtungsentscheidung (2026-11-30): von Hand modelliert statt prozedural

Figuren, Kleidung, Ruestung, Waffen, Gebaeude, Requisiten und Karten werden von Hand modelliert (Blender) und am
Concept Art gemessen; die Engine importiert sie nur. Neue prozedurale Generatoren entstehen nicht mehr, der
SDF-Sculptor und die per Code gebauten Gebaeude werden nicht weiter ausgebaut und bleiben nur Platzhalter, bis ein
handgemachtes Teil sie ersetzt. Handgemachte Teile bringen ihre eigenen LOD-Stufen mit (beliebig viele) und duerfen
offene Flaechen haben (Maentel vorn und hinten offen). Die Tests pruefen Gueltigkeit und Budgets, keine feste
LOD-Anzahl und keine geschlossenen Maentel. Phase 1 unten ist damit der Hauptweg, nicht mehr ein Pilot.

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
  `docs/concept/masks/masks_review.png` zur Sichtkontrolle. Nur noetig, wenn sich Ziele aendern. Pro Ansicht
  korrigieren `cut` (ein Polygon oder eine Liste: Schatten, Haarglanz), `keep` (zu Unrecht verlorene Teile wie Shorts
  oder Zehen) und `gaps` (Saatpunkte: hintergrundfarbige Luecken zwischen Arm und Rumpf oder den Beinen werden
  geflutet und entfernt) die Maske.
- Konsistente Masken: KI-Blaetter widersprechen sich zwischen den Ansichten (Schuetze: Ruecken rund 15 % schmaler als
  die Front, eine Seite um gut einen Grad gekippt), 99 % IoU gegen das rohe Blatt sind fuer einen einzigen Koerper
  unmoeglich. `tools/consistent_concept_masks.py` leitet pro Koerperziel Silhouetten ab, die ein Koerper treffen kann:
  Front und Ruecken behalten ihre Pose und treffen sich pro Zeile in der Breite (geometrisches Mittel von Rumpf und
  Beinen), beide Seiten werden der Median aus rechter und gedrehter linker Seite
  (`masks/<ziel>_<ansicht>_konsistent.png`). `concept_compare.py` meldet daneben die IoU gegen diese Masken
  ("konsistent"). Ziel: konsistent >= 0.97 je Ansicht, gegen das rohe Blatt hoechstens rund einen Punkt unter der
  erreichbaren Decke.
- Pose je Ansicht ist erlaubt, Koerperverformung je Ansicht nicht (ein Koerper im Spiel): `--armwinkel`,
  `--beinwinkel`, `--armvor`, `--ellbogen`, `--neigung` (ganze Figur um die Huefte), `--schulter` (Schultern
  hochgezogen, Armwinkel bleibt). Die Seiten des Schuetzen-Blatts zeigen haengende Arme.
- Die Menschenkoerper sind jetzt von Hand modelliert: `tools/blender/bodies/human.py` (Pinselstriche auf dem
  MakeHuman-Netz, `tools/blender/mm_sculpt.py`) schreibt `assets/models/bodies/human.mhc`, das Spiel nimmt es vor
  `concept_fit.mhc`. Der Abgleich unten bleibt das Mass, die Form entsteht von Hand.
- `tools/fit_concept_body.py` passt die Menschenkoerper an (`assets/human/concept_fit.mhc`, Korrektur in Bindungslage
  je Geschlecht, gilt fuer alle Menschenkoerper). Zuerst das Skelett: Schultergelenke nach innen und Armlaenge
  je Geschlecht aus den Proportionszielen unten (nicht angepasst: das Blatt verkuerzt die Arme vorn und hinten, und die
  IoU duenner Arme ist ein zu schwaches Signal). `buildHumanBody` setzt es beim Gelenkaufbau um: Ellbogen und Hand
  wandern mit, die Rumpfhaut um die Schultern rueckt weich mit nach innen. Die Haut allein kann das nicht: zu breite
  Gelenke unter schmaler Haut ergaben eine Schwimmhaut unter den Achseln und eingedrueckte Brueste. Das Vergleichsfeld ist 640 breit, damit Fingerspitzen zaehlen (bei 448 fielen
  zu lange Arme nicht auf). Danach aendert sich der Koerper nur ueber glatte Querschnittsprofile je
  Segment (`tools/body_segments.py`: Rumpf, Hals, Ober-/Unterarme, Ober-/Unterschenkel; je Stuetzstelle Breite
  aussen/innen und Tiefe vorn/hinten, Hals nur wenig; am Rumpf bewegt die Breite die Flanken und die Tiefe Brust und
  Ruecken), so bleibt die Oberflaeche faltenfrei. Die Brust gehoert nicht zu den Rumpfprofilen: skaliert um die
  Rumpfmitte quetschte das Verschmaelern des Brustkorbs (Breite bis -40 % auf Brusthoehe, weil MakeHumans Brueste seitlich
  ueber die Flanken quellen) die Brueste flach und schmal. Jetzt werden die Rumpfprofile auf der Brustwand ausgewertet
  (`BustRegion`: derselbe Koerper mit Brust-Regler 0, weich um jede Brust eingeblendet, weil der Regler beim Mann auch
  den Brustkorb bewegt), und das Gewebe darueber (Koerper minus Wand) faehrt unveraendert mit, ohne Naht um die Brust.
  Vier eigene Parameter formen es: `bust.groesse` (skaliert das Gewebe, nie kleiner: die Koerbchengroesse ist Sache des
  Brust-Reglers), `bust.hoch` (hebt, Obergrenze haelt die Brustwarze etwa einen Kopf unter dem Kinn), `bust.straffung`
  (hebt, je weiter vorn, desto mehr; nie absenkend) und `bust.innen` (zur Mitte, ohne das Dekollete zu quetschen).
  Die Brustmuskeln des Mannes haben engere Grenzen (`PEC_RANGES`: wenig Hub, kein Versatz zur Mitte). Eine erste Fassung mit
  freien Verschiebungen je Scheitelpunkt traf die Umrisse besser, zerknuellte aber die Oberflaeche: Ergebnisse
  immer auch schattiert ansehen, nicht nur die IoU. Pro Durchgang Masken und gehaeutete Haut aus `mm_charview`
  (`--body-obj`: Lage, lineare Haeutung, Koerperteile, Knochengewichte, Gelenke), Umriss-Scheitel ziehen auf den
  Konzeptumriss, Scheitel ausserhalb nach innen; kleinste Quadrate fuer Profile und Muskelmassen
  (`tools/body_masses.py`: Trapezius, drei Deltoidkoepfe, Brust, Latissimus, Bizeps, Trizeps, Unterarm, Gesaess,
  Hueftbogen, Quadrizeps, Beinbeuger, Wade, Halsneigung; je Geschlecht begrenzt), die Posen stehen fest aus
  `targets.json`. Front und Ruecken passt es an das rohe Blatt an
  (Front und Ruecken des Schuetzen-Blatts widersprechen sich in 3D: Arme und Huefte hinten schmaler, kein Koerper
  trifft beide), die Seiten an die konsistente Seite. Gewichte `VIEW_WEIGHTS`: Front 1.0, Seiten 0.7, Ruecken 0.4
  (die Front zaehlt am meisten); behalten wird die Tabelle mit der besten gewichteten IoU.
  Danach formt `TorsoShaper` den Rumpf auf recherchierte Masse statt auf die IoU (12 Durchgaenge, glatte Felder).
  Mann: Rumpfbreiten je 2 % Hoehe (`tools/torso_widths.py`: nur die Rippenflanke bewegt sich, Bideltoid mit haengenden
  Armen 31.0 %). Frau: Taille und Huefte bleiben wie aus dem Silhouetten-Fit (Ziel-Breiten mit begrenzter Stufe je 2 %
  nahmen die Kurven, im GL-Vergleich klar schlechter), die Gesaesskontur hinter der Oberschenkelachse wird auf die
  runde, hohe Form vor den Muskelmassen gehalten (`tools/rear_contour.py`, Scheitel etwa 4.9 % bei 46 %), und die
  gefittete Brust wird nur verfeinert (`tools/bust_form.py`): die Schale (Koerper minus Flachbrust) wird geglaettet und
  mit einer Hermite-Kurve auf die alte Spitzenhoehe gebracht (runder Scheitel, weiche Unterbrustfalte), die Brust um
  1 % Koerperhoehe gehoben (starres Band, Uebergang ueber Schluesselbein und Rippen) und der obere Pol je Brustsaeule
  nach vorn gefuellt, bis die Seitenkontur von der Drosselgrube bis zum Scheitel jede Zeile steigt und flach in den
  Scheitel laeuft (Konturen aus dem Rumpfnetz, `tools/trunk_contour.py`). Ein Neuaufbau aus der Flachbrust (Kuppel auf
  neuer Rippenwand) ergab kleinere, haengende Brueste mit Seitenfalte und Mulde darueber und wurde verworfen. Die
  Achselnaht wird danach entfaltet (`ArmpitRelaxer`).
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

### Proportionen (attraktiv und konzepttreu)

Das Skelett und grobe Masse folgen Zielwerten aus Zeichenlehre und Attraktivitaetsforschung; wo das Blatt extrem ist,
geht die Forschung vor, die Haut passt der Silhouetten-Fit an. Gemessen am Bindungsmesh (`--body-obj`, Kopf = Scheitel
bis Kinn):

| Mass | Ziel | Quelle |
|---|---|---|
| Koerperhoehe | 8 Koepfe (heroisch 8-8.5) | Loomis, Proko "Idealistic Figures" |
| Deltoidbreite Mann | ~2 1/3 Koepfe | Loomis |
| Schultergelenke Mann / Frau | ~0.21 / ~0.19 der Hoehe, Spannweite ~1.0-1.03 der Hoehe | Anthropometrie; Armlaenge hat keinen Attraktivitaetseffekt (Versluys et al. 2018) |
| Taille/Brust-Umfang Mann | ~0.7 (Schulter/Taille ~1.6), schlank-muskuloes (~12-15 % Fett) | Swami & Tovee; Studie China/Litauen/UK 2025 |
| Taille/Huefte-Umfang Frau | ~0.7 im Mittel bevorzugt | Singh 1993, Meta-Analyse Uni Wien (d = 0.70) |
| Beinlaenge | Durchschnitt bis +0.5 SD, nie extrem | Sorokowski et al. 2011 (27 Laender), Versluys et al. 2018 |
| Brustwarzen / Nabel / Schritt | je ein Kopf tiefer ab dem Kinn | Richer/Loomis |
| Halsform | nach vorn geneigter Zylinder, hinten laenger als vorn; Kopfwender als V vom Ohr zur Drosselgrube; der Hals steckt in der Schultermasse | [Proko](https://www.proko.com/course-lesson/how-to-draw-neck-muscles-anatomy-and-motion/notes), [Dessindigo](https://dessindigo.com/en/blog/drawing-tutorial/how-draw-neck) |
| Halsumfang / Halslaenge Mann, Frau | Median 38.7 / 32.9 cm und 11.2 / 10.8 cm (ANSUR II, Normalbevoelkerung); das heroische Blatt geht vor | [PMC6994911, Tabelle 2](https://pmc.ncbi.nlm.nih.gov/articles/PMC6994911/table/T2) |
| Trapezius | von der Schaedelbasis zum aeusseren Schluesselbein, Akromion und zur Schulterblattgraete, dazu die Raute am oberen Ruecken; Hals-Schulter-Linie von vorn glatt konkav | [NCBI NBK536933](https://www.ncbi.nlm.nih.gov/books/NBK536933/) |
| Schulterguertel | Schluesselbein von der Drosselgrube zum Akromion, Akromion setzt sich davon ab, Schulterblattgraete zwischen Trapezius und Deltoid | [Anatomy for Sculptors](https://anatomy4sculptors.com/blog/shoulder-bony-landmarks/) |
| Deltoid | runde Kappe aus drei Koepfen (Schluesselbein, Akromion, Graete), die etwa auf halber Oberarmhoehe zusammenlaufen | [Anatomy for Sculptors](https://anatomy4sculptors.com/blog/shoulder-bony-landmarks/), [NCBI NBK536933](https://www.ncbi.nlm.nih.gov/books/NBK536933/) |

Umgesetzt (Mann vorher -> nachher): Schultergelenke 0.295 -> 0.211 der Hoehe (Regler Schultern 1.0 -> 0.5, dazu
5.4 cm Gelenkversatz je Seite in der Fit-Tabelle), Armlaenge x0.975, Spannweite 1.14 -> 1.03, Kopf 7.7 -> 7.9
Koepfe (Regler Kopf 0.33 -> 0.16). Frau: 8.0 Koepfe, Gelenke 0.19, Spannweite 0.95, unveraendert.

### Phase 1: Blender als Asset-Werkzeug (Pilot: Gewehr und Schulterplatten des Schuetzen)

- Blender headless ueber `bpy` (PyPI), ein Python-Skript pro Teil unter `tools/blender/`: Modellierung mit
  Fasen/Subdivision, UV-Abwicklung, Bake von Normal-, AO- und Kruemmungs-Maps aus der High-Poly-Version.
- Export in ein eigenes Binaerformat (wie `makehuman.mhb`) oder glTF; Engine-Import starrer und geskinnter
  Teile mit eigener Texturebene (Erweiterung der Figuren-Arrays, Bindungen 12-14).
- Auch weiche Kleidung (Maentel) wird modelliert; die Anpassung an gemorphte Koerper uebernimmt ein Wrap-Deformer
  statt des Sculptors.
- Abnahme: Pilot-Teile im Vergleichsstand messbar naeher am Konzept, Bench (Potato, 1080p) im Budget.
- Stand: Importpfad fertig (`tools/blender/mm_export.py` -> `.mmm`, `game/content/model_asset.*`, Waffen ueber
  `weaponAssetName`/`offhandAssetName`, Code-Modell als Rueckfall). Erstes Teil: Dampfgewehr
  (`tools/blender/weapons/rifle.py`, 4160/2864/396 Dreiecke in drei eigenen LOD-Stufen). Das Figurenbudget ist dafuer
  auf 16000/8000/1600 verdoppelt (Waffen weiter 19 %).
- Alle Waffen und Schilde sind jetzt handmodelliert (gemeinsame Dampfteile in `tools/blender/mm_steam.py`: Griff,
  Knauf, Dampfzylinder, Zahnrad, Manometer, Abzug; `mm_kit.blade` fuer Klingen mit Loechern und Keilschliff):
  Hackmesser 1644/592/124 (zwei je Klinge), Falchion/Saebel 1904/904/170, Dampfhammer 3172/1452/328, Laternenstab
  2956/1524/468, Turmschild 2788/1234/214 (mit dem Hammer 5960/2686/542 im Waffenbudget 6112/3072/640),
  Schutzschild 1808/688/204. Die Code-Modelle in `weapons.cpp` bleiben nur als Rueckfall ohne `.mmm`.
- Ruestung: Teile im Knochenraum (`tools/blender/armour/`, `emitArmourAsset`), modelliert am echten Koerper aus
  `mm_charview --body-obj` (`.frames`). Erstes Teil: Kammschulterplatte des Schuetzen (`pauldron_crested`, 3032/1092/240
  Dreiecke, Kappe mit Kamm und gebogener Kante, Lamelle darunter, Messingrand und Nieten). Kniebuckel (`knee_cop`
  1372/624/100, `knee_cop_gear` mit Zahnrad 1540/792/100) und geschuppte Armschienen (`bracer_lamed` 2030/1020/176, vier
  Lamellen, Messingkanten, Nieten, Riemen mit Schnallen) sind um einen Nennzylinder modelliert und werden auf das echte
  Glied gelegt (`emitWrappedArmourAsset`): Hoehe ueber der Haut bleibt, duenne und kraeftige Koerper passen gleich.

### Phase 2: stilisierter Koerper (Muskeln)

- Muskelrelief als Normal-Map in den UVs des MakeHuman-Koerpers: `assets/human/skin_muscle.dds` (weiblich,
  maennlich, Bindung 10), pro Figur nach Muskel- und Gewichtsregler eingeblendet (`SlotMaterial::muscleRelief`,
  `DynamicInstance`, `surface.w`), damit ein beleibter Stadtbewohner kein Sixpack bekommt.
- Das Relief ist von Hand gelegt: `tools/blender/bodies/muscles.py` setzt jeden Muskelbauch, jede Furche und jeden
  Grat einzeln auf die Bind-Haut des handmodellierten Koerpers (Punkte per Strahl vom Knochen bzw. der Rumpfachse auf
  die Haut, links gelegt und gespiegelt; Hoehen in Millimetern je Geschlecht; maennlich: Brust mit Unterkante, Sixpack
  mit Linea alba und Zwischensehnen, Schraege, Saegemuskel, Deltoid, Bizeps, Trizeps, Unterarm, Trapez, Latissimus,
  Schulterblatt, Rueckenstrecker, Gesaess, Quadrizeps mit Vastus medialis, Sartorius, Beinbeuger, Waden, Schienbein;
  weiblich weich: Schluesselbeine, Mittellinie, Nabel, Wirbelsaeule, Schulterblaetter, Rueckengruebchen, nichts auf der
  Brust). Ergebnis ist die Strich-Datei `assets/models/bodies/human_muscles.json` (`tools/blender/mm_relief.py`);
  `tools/bake_muscle_relief.py` wertet sie pro Texel auf dem Bind-Mesh aus, die Steigungen entstehen als zentrale
  Differenzen in 3D im Rahmen der glatten Bind-Normale (keine UV-Ableitungen, also keine Kanten an Dreiecken und
  UV-Naehten). Das prozedurale `tools/muscle_anatomy.py` backt das Relief nicht mehr.
- `tools/preview_muscle_relief.py` zeigt das Ergebnis ohne Spielclient neben den Konzeptausschnitten (CPU-Rasterizer,
  Front, Ruecken, Seiten, Nahaufnahmen). Die grossen Massen (Deltoid, Brustmuskel, Waden) gehoeren weiter in die
  Silhouette (Fit).
- Unterwaesche: `tools/bake_underwear.py` malt die Schnitte des Koerperblatts auf die Haut, ohne eigene Geometrie, damit
  nichts durch Ruestung stoesst (Mann: kurze Hose mit Bund, Guertel, Schnalle und Rippen an den Seiten; Frau: Dreieckscups
  mit Neckholder, Ring und Rueckenband, hoch geschnittener Slip mit Niete). Jede Kante haengt an gemessenen Landmarken
  (Schritt, Huefte, Taille, Brustspitze, Hals), folgt also einer neuen Koerperform nach einem neuen Bake. Reihenfolge nach
  einem Fit: erst Unterwaesche, dann Muskelrelief. `skin_underwear.dds` (Bindung 19) traegt Kantenabstand und Stoff/Metall,
  `skin_underwear_normal.dds` (Bindung 20) das Stoffrelief; DYNAMIC_FS bildet daraus Kante, Paspel, Satinglanz und Metall.
  `tools/preview_underwear.py` zeigt das Ergebnis ohne Spielclient neben den Konzeptausschnitten.
- Aeltere Prototypen: `tools/muscle_relief/` (Vorschau `docs/concept/pilot/muskelrelief_prototyp.jpg`) und der
  prozedurale Bake, beide vom handgelegten Relief abgeloest.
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

## Handmodellierte Figuren-, Waffen- und Textur-Pipeline (Stand 2026-11)

- **Abkehr von prozeduraler Ruestungserzeugung fuer Heldenklassen**: Die acht spielbaren Klassenfiguren
  (`Schuetze`, `Schuetzin`, `Bollwerk`, `Bollwerk-Kriegerin`, `Feldscherin`, `Feldscher`, `Klinge`,
  `Klinge-Kaempfer`) laden handmodellierte, geskinnte Multi-Material-`.glb`-Outfits und Frisuren aus
  `assets/models/characters/*.glb` (erzeugt durch `tools/author_character_models.py`, Knochen 0–18 nach
  `HumanoidRig`) auf die MakeHuman-Gesichter und -Koerper (`characters.cpp::appendHeroGlbOutfit()` mit
  LBS-Retargeting ueber `S.B[b] * characterInverseBind()[b]` und Normalen-Abstandspruefung gegen `BodyField`).
- **Handmodellierte Waffen-`.glb`s**: Alle sechs Haupt-/Nebenhandwaffen (`rifle.glb`, `hammer.glb`,
  `tower_shield.glb`, `lantern_staff.glb`, `cleaver.glb`, `sabre.glb` unter `assets/models/weapons/`) ersetzen die
  prozeduralen Grundkoerper in `weapons.cpp`, unter Beibehaltung der Dampfantriebs-Teile und Dampfduesen.
- **2K-PBR-Texturen (`scan_*`)**: `tools/author_textures.py` + `mm_texbake --scans` erzeugen 2K-BC7/BC5-Atlanten
  (`scan_{city,character,terrain,vegetation,undercity}_{albedo,normal,aux}.dds`) aus CC0-Scans und handgezeichneten
  Stoff-, Brokat-, Stepp-, Filigran- und gotischen Kalkstein-Schichten.
- **Erhoehtes LOD-Budget**: `CharacterLodPolicy` in `game/content/characters.hpp` traegt `{28000, 12000, 2400}`
  Dreiecke (Pixelschwellen `{180, 55}` px), `MODEL_FILE_VERSION = 42` in `model_cache.hpp`, und abgesenkte
  Vereinfachungsfehler fuer LOD0–LOD2.
