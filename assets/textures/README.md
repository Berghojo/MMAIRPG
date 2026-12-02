# Fotoscan-Materialien (CC0-1.0 Standard)

Alle fuenf Engine-Materialsaetze (`scan_terrain`, `scan_vegetation`, `scan_character`, `scan_city`,
`scan_undercity`) liegen fertig gebacken in `assets/textures/scans/` (512 px BC5/BC7 DDS-Arrays aus den
gepinnten 2K-Fotoscans in `manifest.json`). Die fruehere prozedurale Texturerzeugung im Standard-Build ist
deaktiviert; `tools/fetch_textures.py` + `mm_texbake --scans` dienen nur noch zum Neu-Packen oder
Hochskalieren der Scans.

## Quellen und Lizenz

Alle Assets stammen von [ambientCG](https://ambientcg.com) und stehen unter **CC0 1.0 Universal**
("All ambientCG assets are provided under the Creative Commons CC0 1.0 Universal License",
<https://docs.ambientcg.com/license/>, geprueft am 2026-11-16; die Seite nennt keine Ausnahmen, die Asset-Seiten
verweisen auf dieselbe Lizenz). Das Skript akzeptiert nur Manifest-Eintraege mit `"licence": "CC0-1.0"`.

| Satz       | Ebene    | ambientCG-ID      | Kachel | Inhalt |
|------------|----------|-------------------|--------|--------|
| terrain    | grass    | Ground037         | 2.1 m  | Wiesenboden |
| terrain    | forest   | Ground076         | 2.0 m  | Waldboden |
| terrain    | rock     | Rock051           | 2.5 m  | Fels |
| terrain    | sand     | Ground054         | 3.5 m  | Sand |
| terrain    | snow     | Snow005           | 2.5 m  | Schnee |
| vegetation | bark     | Bark014           | 1.2 m  | Rinde (Nadeln/Blaetter/Birke bleiben prozedural) |
| city       | brick    | Bricks105         | 2.4 m  | Russiger Ziegel (2:1, zum Quadrat wiederholt) |
| city       | cobble   | PavingStones142   | 2.0 m  | Kopfsteinpflaster |
| city       | plaster  | Plaster007        | 2.0 m  | Putz |
| city       | slate    | RoofingTiles001   | 2.0 m  | Dachziegel/Schiefer |
| city       | iron     | MetalPlates013    | 1.6 m  | Rostige, genietete Eisenplatten |
| city       | brass    | Metal058C         | 1.0 m  | Oxidiertes Kupfer/Messing |
| city       | wood     | Planks039         | 1.5 m  | Verwittertes Holz (2:1, zum Quadrat wiederholt) |
| city       | concrete | Concrete047A      | 2.0 m  | Beton |
| character  | canvas   | Fabric030         | 0.25 m | Grauer Leinwandstoff, sauber |
| character  | twill    | Fabric077         | 0.25 m | Denim-Koeper, diagonale Rippen (Mantelwolle, Drillich) |
| character  | leather  | Leather037        | 0.35 m | Sauberes, feinnarbiges Leder |
| character  | brushed  | Metal009          | 0.5 m  | Gebuerstetes Metall mit leichten Kratzern |
| character  | hammered | Metal048C         | 0.4 m  | Abgenutztes Messing, weiche Dellen |
| character  | plate    | Metal038          | 0.5 m  | Zerkratzte dunkle Stahlplatte |
| character  | rubber   | Plastic012B       | 0.3 m  | Mattschwarzer Gummi (Schlaeuche, Dichtungen) |
| undercity  | brick    | Bricks097         | 2.0 m  | Schmutziger Industrieziegel |
| undercity  | floor    | Tiles130          | 2.3 m  | Gebrochene Steinplatten (2:1, zum Quadrat wiederholt) |
| undercity  | iron     | MetalPlates010    | 1.6 m  | Dunkle genietete Eisenplatten mit Roststreifen |
| undercity  | rust     | Metal053C         | 1.5 m  | Beschaedigtes, rostiges Eisen |
| undercity  | brass    | Metal058B         | 1.0 m  | Oxidiertes Kupfer/Messing mit Gruenspan |
| undercity  | grate    | MetalWalkway013   | 1.0 m  | Gitterrost; Loecher dunkel eingebacken (`"holes": "dark"`, Opacity-Karte) |
| undercity  | concrete | Concrete040       | 1.4 m  | Rauer brauner Beton (Gewoelbe) |

Figurensatz (`scan_character_*`): die Figurenmaterialien sind keine Farben, sondern Modulationen der Slot-Palette
(Albedo = Multiplikator x0.5, Alpha = Rauheitsversatz um 0.5). `mm_texbake --scans` rechnet die Fotos deshalb um
(`scan::toModulation`): relative Helligkeit (Farbanteil, Kontrast und Rauheitskontrast aus `game::CHARACTER_SCAN`
in `game/content/materials.hpp`), pro Kanal auf den Mittelwert des Rezepts skaliert. Poren und Haar bleiben
prozedural (Rezept). Eine gescannte Ebene bringt ihre echte Kachelgroesse (`tile_m`, `scan_character_tiles.txt`)
mit; sie ersetzt die Rezeptkachel des Slots, die Reliefstaerke wird mit `CHARACTER_SCAN.reliefStrength`
multipliziert, und DYNAMIC_FS laesst fuer gescannte Stoffe das Ausblenden der Rezept-Fadenstruktur weg.

Unterstadt-Satz (`scan_undercity_*`, nur mit Scans vorhanden, Reihenfolge `game::UndercityLayer`): die vergrabenen
Werke (DYNAMIC_FS Materialtypen 5/6, Textureinheiten 21-23). Fehlt der Satz, bleiben die prozeduralen Ziegel,
Platten und Gitter.

Jede Datei gibt es in 2K (gepinnt) und 4K (URL vorhanden, Hash beim ersten Laden mit `--pin` eintragen und den
Diff pruefen). Die Terrain-Reihenfolge entspricht `game::TerrainLayer` (grass, forest, rock, sand, snow);
eigene Erd-/Kiesebenen gibt es nicht, der Shader mischt sie aus Waldboden/Sand.

## Erzeugen

```sh
# Downloads sind nicht vertrauenswuerdig: eigenes Verzeichnis ausserhalb des Repos, Python mit -I
uv run -q --with pillow --with numpy python -I tools/fetch_textures.py all \
    --dl /pfad/ausserhalb/dl-tex --texbake build-check/mm_texbake \
    --out build-check/assets/textures --res 2k            # oder --res 4k, --sets terrain,city,character,undercity
python3 -I tools/fetch_textures.py --selftest             # Manifest-/Hash-Pruefungen (nur Standardbibliothek)
```

Oder per CMake: `-DMM_FETCH_TEXTURES=ON -DMM_TEX_DL_DIR=/pfad/ausserhalb`, dann `cmake --build <dir> --target fetch_textures`.
Kein Teil davon ist fuer CI oder `tools/check.sh` noetig.

Ablauf: `fetch` (HTTPS, sha256 muss passen, sonst Abbruch) -> `unpack` (nur die Bildkarten, frisches Verzeichnis)
-> `convert` (Pillow dekodiert nach MMSC, siehe `engine/render/scan_material.hpp`; OpenGL-Normalen bevorzugt,
DirectX-Normalen werden markiert und von `mm_texbake` am Gruenkanal gespiegelt) -> `bake`
(`mm_texbake --scans`: Albedo+Rauheit BC7, Normalen BC5 mit Toksvig-Rauheit, Aux = AO + Hoehe BC5 wie die
prozeduralen Saetze). Ergebnis: `scan_<satz>_{albedo,normal,aux}.dds` und `scan_<satz>_tiles.txt` (Kachelgroesse
in Metern pro Ebene) neben den prozeduralen Dateien.

## Laden im Spiel

`Game::loadTextures` sucht pro Satz `scan_<satz>` > `ultra/<satz>` > `<satz>` und streamt das Gefundene unter dem
VRAM-Budget des Presets (`--tex-budget <MB>` ueberschreibt es). Fehlende Scans -> prozedurale Bakes.

Stadt-Satz (`scan_city_*`, nur mit Scans vorhanden): Ebenenreihenfolge `game::CityLayer` in
`game/content/materials.hpp`:

| Ebene | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|-------|---|---|---|---|---|---|---|---|
| Name  | C_BRICK | C_COBBLE | C_PLASTER | C_SLATE | C_IRON | C_BRASS | C_WOOD | C_CONCRETE |

API: `const mm::MaterialArrays& Game::cityMaterials()` liefert `albedo` (sRGB-BC7, a = Rauheit), `normal` (BC5,
Tangenten-xy) und `aux` (r = AO, g = Hoehe) als `GL_TEXTURE_2D_ARRAY`; `tex == 0`, wenn keine Stadt-Scans
vorliegen (dann prozedural schattieren). Kachelgroessen stehen in `scan_city_tiles.txt` (eine Zahl pro Zeile in
Ebenenreihenfolge, 0 = Standard). Die Texturen werden gestreamt: bis zur vollen Aufloesung sind nur die kleinen Mips da, das
Sampling ist trotzdem jederzeit gueltig.
