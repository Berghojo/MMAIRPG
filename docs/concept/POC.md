# Konzept-Look: Proof of Concept

Ziel: die Grafik naeher an die Concept Arts (`classes_all.png`, `classes_bollwerk_feldscher_klinge.png`) bringen.
Dieser Stand ist ein **Prototyp im Engine**, umschaltbar, damit vor der vollen Entwicklung entschieden werden kann,
welche Richtung weiterverfolgt wird.

```sh
./build/mmairpg --style konzept            # im Spiel: F4 schaltet zwischen Standard und Konzept um
```

## Was die Concept Arts ausmacht

| Merkmal | Concept Art | Spiel vorher |
|---------|-------------|--------------|
| Palette | Messing, Kupfer, Umbra, Rot als Akzent; kaum Gruen/Blau | neutrale Tageslichtfarben, blaue Reflexe |
| Luft | dichter, warmer Kohlerauch; Tuerme verschwinden gestaffelt im Dunst | klare Luft, Dunst nur nachts |
| Malstil | flaechige Pinselstriche im Hintergrund, Figuren scharf und detailreich | durchgehend fotografisch-glatt |
| Silhouetten | klare Konturen, warmes Gegenlicht an den Raendern | Figuren verschmelzen mit dem Hintergrund |
| Materialien | abgenutztes Leder, gehaemmertes Messing, Nieten, Stoff mit Struktur | prozedurale Detailtexturen |
| Lichter | gluehende Laternen, Glut, Funken | Laternen ohne viel Bloom |

## Was der Prototyp umsetzt

1. **Konzept-Zweig im Tonemapping** (`TONEMAP_FS` in `engine/render/shaders_post.hpp`, `u_look = 1`):
   - Kuwahara-Filter (4 Quadranten, 3x3) als Malstil, erst ab ~10 m und bis 85 % in der Ferne: Figuren bleiben scharf.
   - Tiefen-Laplace-Konturen: Ebenen haben in Reverse-Z eine lineare Tiefe im Bildraum, also reagieren nur
     Silhouetten und Kanten. Aussenseite = Tuschelinie (Umbra), Innenseite = warmes Randlicht, dessen Staerke
     von der Helligkeit des Hintergrunds abhaengt (Licht "umfliesst" die Figur aus dem Dunst).
   - Messing/Umbra-Grading: Gruen- und Blautoene Richtung Sepia, Rot/Messing bleiben; Split-Toning, geoeffnete
     Schatten, angehobene warme Schwaerzen, braune Vignette, statisches Leinwandkorn; Bloom 0.14 statt 0.08.
2. **Atmosphaere** (`game.cpp`, Block `CONCEPT`): warmer Rauchnebel zu jeder Tageszeit (Dichte x1.6..2.6,
   Tint Amber), mehr Wolken, etwas Laternendunst auch am Tag.
3. **CC0-Fotoscans** (ambientCG, `assets/textures/manifest.json`, `tools/fetch_textures.py`):
   - Gelaende, Rinde und Stadt (vorhandene Manifest-Eintraege) jetzt tatsaechlich geladen und gebacken.
   - **Neu: Figurensatz** - Leinwand, Denim, Leder, gebuerstetes und gehaemmertes Metall. `mm_texbake --scans`
     rechnet die Fotos in Modulationsebenen um (`scan::toModulation`), denn Figurenmaterialien sind
     Multiplikatoren auf die Slot-Palette, keine Farben.

Kosten: nur bei aktivem Konzept-Look; ein Vollbild-Pass bleibt einer (alles im Tonemap-Shader). Pro Pixel 9 Tiefen-
und bis zu 36+4 Farb-Fetches (Kuwahara nur in der Ferne) auf Renderaufloesung. Erwartung: ~0.2-0.4 ms auf einer
RTX 2060 bei Potato (Renderskalierung 0.5). **Nicht gemessen** - der Prototyp wurde nur auf llvmpipe gerendert;
`MM_BENCH_SIZE=1920x1080 tools/bench.sh potato` auf echter GPU steht aus.

## Grenzen (Ergebnis des PoC)

- Die groesste Luecke sind die **Figuren** selbst: dunkle Materialien, wenig Glanz auf Messing, keine
  Nieten/Schnallen in der Geometrie. Post-Processing allein bringt sie nicht auf Concept-Art-Niveau.
- Die **Stadtsilhouette** (gotische Tuerme, Bruecken, Luftschiffe) fehlt; der Dunst hat in der Uebersicht wenig
  zu staffeln.
- Konturen sind 1 Pixel auf Renderaufloesung; bei Potato (0.5) werden sie nach dem Hochskalieren weich.
- Gelaende in der Uebersicht wirkt oliv; die Wiese braucht fuer diesen Look eine eigene Palette.

## Stand der vollen Entwicklung

- **Schritt 1, Figurenshading - erster Durchgang** (`DYNAMIC_FS`, nur mit Konzept-Look; Flag `u_fogTint.w`):
  Kruemmung aus Bildschirm-Ableitungen der Geometrienormale (`surfaceCurvature`). Metall wird an konvexen Kanten blank
  gerieben (gleicher Farbton, glatter), Hohlraeume (Vertex-AO, konkav) oxidiert und verrusst; Leder und Stoff an
  Kanten heller gescheuert, Schmutz in Falten (`conceptWear`). Dunkles Metall bekommt eine Oxid-Untergrenze
  (Luminanz 0.1, braeunlich) - schwarzes Metall spiegelt sonst gar nichts und wirkt wie Kunststoff. Warmes
  Fresnel-Randlicht aus dem Dunst, auf Metall mit der Albedo getoent (goldene Messingkanten), plus warmes statt
  blaues Umgebungslicht auf Metall (`conceptLight`). Offen: Anisotropie fuer gebuerstetes Metall, Kanten aus der
  Hoehe der Scans statt nur aus der Geometrie, ein eigenes Charakter-Key-Light.

## Vorschlag fuer die volle Entwicklung (Reihenfolge nach Wirkung)

1. **Figurenshading** (DYNAMIC_FS): Messing/Kupfer als echtes Metall mit Anisotropie und Kantenabnutzung
   (Hoehe/AO der Scans fuer "edge wear"), Fill- und Rim-Licht im Material statt im Bildraum, Charakter-Key-Light.
2. **Figurendetail**: Nieten, Schnallen, Zahnraeder, Riemen als Outfit-Layer in `sculpt_outfit.cpp`; Klassenlooks
   an die Concept Arts angleichen (Bollwerk-Kesselruestung, Feldscher-Laterne, Klinge-Hackmesser, Schuetze-Mantel).
3. **Stadtsilhouette**: Turm-, Bruecken- und Schornstein-Module im Baukasten, Luftschiffe als animierte Props.
4. **Atmosphaere**: Glut-/Ascheteilchen ueber der Stadt, Rauchsaeulen aus Schornsteinen (Gaslight-Dampfpool),
   dramatischerer Himmel (Wolkenschichten mit Sonnenkante).
5. **Look-Feinschliff**: Kuwahara anisotrop (Strukturtensor) fuer echte Pinselrichtung, Konturen auf
   Ausgabeaufloesung, Palette als 3D-LUT (vom Art Director einstellbar), Messung im Bench pro Preset.

## Pruefliste fuer den Playtest

- F4 im Spiel: Umschalten ohne Ruckler, Qualitaetswechsel (F2) behaelt den Stil.
- Stadt bei Tag/Daemmerung/Nacht: Dunst nicht zu dicht, Laternen gluehen, keine Banding-Stufen im Nebel.
- Unterstadt/Bosskampf: Figuren lesbar, Telegraphs gut sichtbar.
- Kamera nah an Figuren: Randlicht flackert nicht bei Bewegung, keine Doppelkonturen an Gelaendern/Gras.
- Figuren mit Leder/Messing/Mantel aus der Naehe (`--showcase <n> --camera 15,-2,0.5`): Scans ohne sichtbare Kacheln.
