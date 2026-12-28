# Karten statt offener Welt (Anfrage #6, Voraussetzung fuer Atoxic und #7)

Stand 2026-11-25. Ziel aus dem Konzept (`docs/concept/city_aetherhaven.png`, `city_atoxic_underground.png`,
`raid_atoxic_reaktor.png`): keine offene Welt, sondern eigenstaendige Karten (Aetherhaven an der Oberflaeche, Atoxic
darunter, spaeter weitere), verbunden durch Aufzuege. Die Fahrt im Aufzug verdeckt das Laden.

## Heute

`Game::Game` (game/game.cpp ~94-190) baut genau eine Welt: Heightfield mit Stadtplateau, `planCity`, Vegetation,
`generateDungeon` (die Reaktor-Werke liegen vergraben unter derselben Oberflaeche, Eingang ueber den Foerderturm),
dann `MeshPool::upload()` (danach statisch), `Renderer` mit diesem einen Heightfield (Gelaende, Gras, `Heightfield::glsl()`),
`StaticProps` fuer die Stadt, Gaslicht-Lichter, `WorldSim` und `NpcSim`. Ein Wechsel der Welt zur Laufzeit ist nicht
vorgesehen; der Raid ist eine Instanz innerhalb derselben Welt (`Ground.dungeon` waehrend eines Laufs).

## Entwurf

### Daten
- `MapId` (Aetherhaven, Atoxic, ...) und `MapDef`: Name, Salz fuer den Seed, Generator (Oberflaeche: Heightfield +
  Stadt + Terrassen; Kaverne: Boden- und Deckenhoehe + Stadt), Licht-Profil (Sonne/Himmel oder Innenraum: keine Sonne,
  Gaslicht, Bezirks-Akzentlichter, Dunst), Texturensaetze, Klangkulisse, Verbindungen (`MapLink`: Aufzug an Ort A in
  Karte X <-> Aufzug an Ort B in Karte Y), Instanzen (der Reaktor-Raid gehoert zu Atoxic).
- Jede Karte ist eine reine Funktion von (Weltseed, MapId) - Invariante 4 gilt pro Karte; Tests bauen jede Karte
  zweimal und vergleichen.

### Laufzeit
- `World` buendelt, was heute in `Game` verstreut ist: Boden (`Ground`/Heightfield bzw. Kaverne), `CityPlan`,
  `CityNav`, Vegetation, statische Props, Lichter, Dampfquellen, die Akteure der Karte, `NpcSim`. `Game` haelt die
  aktuelle `World` und baut die naechste.
- **Bauen im Hintergrund:** die GPU-freien Teile (Plan, Meshes, Navigation, Platzierung) laufen im `JobSystem` waehrend
  der Fahrt; das Hochladen auf die GPU passiert in Scheiben pro Bild mit festem Zeitbudget (wie `TextureStreamer`).
- **MeshPool:** ist heute nach `upload()` statisch. Noetig ist ein Pool je Karte (plus ein globaler fuer Figuren,
  Waffen, Aufzugskabine) oder ein wachsender Pool mit Freigabe; `StaticProps` wird je Karte neu angelegt.
- **Renderer:** Gelaende- und Graspass haengen am einen Heightfield. Fuer Kavernen kommt eine Deckenflaeche dazu
  (umgedrehtes Gelaende), und `Heightfield::glsl()` wird je Karte parametrisiert. Invariante 1 gilt dann fuer jede
  Hoehenfunktion (Boden, Decke, Terrassen) einzeln: C++ und GLSL bitgleich, ein Test je Funktion.
- **Aufzugsfahrt:** eine kleine, immer geladene Szene (Kabine, vorbeiziehender Schacht mit Parallaxe, Tiefenanzeige,
  Geraeusche, Gespraeche der Gruppe). Die Fahrt dauert mindestens ~15 s und so lange, bis die Zielkarte fertig ist;
  dann oeffnen die Tueren in der Zielkarte. Die Gruppe (auch Bots) faehrt mit; alte Karte wird danach freigegeben.
- **Netz (spaeter):** ein Kartenwechsel ist eine Uebergabe der Akteure an die Simulation der Zielkarte.

### Atoxic (die unterirdische Stadt)
- Kavernen-Generator: Boden- und Deckenhoehe mit Pfeilern, Tropfsteinen, Schluchten mit Wasserfaellen; Terrassen und
  Bruecken ueber die Schluchten.
- Bezirke nach dem Konzept: Die Schmelze (Giesserei, orange, Lava/Schlacke), Die Tiefe (Zuflucht, gestapelte Haeuser,
  rote Neon-Schilder, Stege), Das Reaktorium (tuerkises Reaktorlicht, Kuppelpalast; Eingang zum Reaktor-Raid), Die
  Kaverne (Forschung, kaltes Blau, Statue, Armillarsphaere).
- Gebaeude: der Stadtbaukasten mit Eisen-/Messing-Stil und Kavernen-Teilen (Bogenbruecken, gestufte Ebenen, rote
  Banner). Licht: kein Sonnenlicht (DYNAMIC_FS kennt Innenraeume schon: negative Saat), Gaslicht-Cluster, Akzentlichter
  je Bezirk, Dunstvolumen.
- Der Reaktor-Raid zieht vom Foerderturm an der Oberflaeche ins Reaktorium um.

### Aetherhaven (#7)
- Terrassen: `Heightfield::plateau` wird zu mehreren Ebenen mit Rampen und Treppen (C++/GLSL gleich), oben ein
  Kathedralen-/Palast-Wahrzeichen, unten ein Fluss mit steinernen Bogenbruecken; Bezirke Innenstadt, Industrie, Hafen,
  Tiefe, Wissenschaft, Aussenbezirk; Fassadensatz aus hellem gotischem/barockem Stein neben dem Ziegelsatz.

## Stufen
1. `MapId`/`MapDef` und `World` herausloesen (`Game::Game` -> `buildWorld(MapDef)`), sichtbar unveraendert; Tests:
   Determinismus je Karte.
2. Pool je Karte und Freigabe; Start in einer Karte per `--karte <name>`; Wechsel zur Laufzeit ohne Fahrt (Debug).
3. Aufzugsfahrt mit Hintergrundbau und Mitnahme der Gruppe; Bauzeit je Karte messen (muss in die Fahrt passen).
4. Atoxic v1: Kavernenboden und -decke, Licht-Profil, Bezirk Reaktorium mit Raid-Eingang.
5. Weitere Atoxic-Bezirke; parallel Aetherhaven-Terrassen, Fluss und Wahrzeichen (#7).

Risiken: statischer MeshPool und StaticProps-Groessen beim Laden, der Renderer am einen Heightfield, Gaslicht-Puffer
mit fester Groesse, Speicher fuer zwei Karten waehrend der Fahrt (Potato-Budget), Bauzeit einer Karte auf schwachen
Rechnern.

## Handplatzierte Bezirke & Landmarken (Stand 2026-11)
- Alle sechs Karten (`innenstadt`, `industriebezirk`, `hafenviertel`, `dietiefe`, `wissenschaftsbezirk`,
  `aussenbezirk`) laden ihre kuratierten Layouts aus `assets/layouts/*.json` ueber `game::loadHandPlacedCity()` /
  `game::loadHandPlacedNature()` (`game/content/city_layouts.hpp/.cpp`), erzeugt von
  `tools/author_city_layouts.py`.
- 14 handmodellierte Multi-Material-Wahrzeichen und -Requisiten in `assets/models/city/*.glb`
  (`GrandCathedral`, `StoneViaduct`, `TriumphalArch`, `FoundryReactor`, `ObservatoryDome`, `ClockCitadel`,
  `DrydockGantry`, `Airship`, `HarborShip`, `HeroStatue`, `AetherOrrery`, `ElevatorPavilion`, `Windmill`,
  `HarborCrane`) werden ueber `buildings_modelled.cpp` geladen und mit automatischen LOD1-Vereinfachungen versehen.
- Sichtweiten: Baukasten-Fassaden (`bayPiece`) schalten erst ab 95 m auf LOD1 (`maxDistance` 1800 m), Wahrzeichen
  tragen `lodDistance[0]` von 160–360 m und `maxDistance` bis 4500 m.
- Terrassierte Strassen (`Heightfield::plateau` + `Ground.plateau`), begehbare mehrstoeckige Gebaeude mit Innenleben,
  Tram-Haltestellen (`TramStop`) und Aufzugspavillons sind pro Bezirk exakt verankert.

## Handmodellierte Bezirke ohne prozedurales Wachstum (Stand 2026-12)
- Alle sieben Bezirke (`assets/maps/<id>/scene.json`, erzeugt von `tools/author_districts.py` aus
  `tools/districts/<id>.py`) sind zu 100 % kuratiert und handmodelliert nach dem Konzept
  (`docs/concept/city_aetherhaven.png` und `docs/concept/city_atoxic_underground.png`). Die alten prozeduralen
  Sprawl- und Himmelsbruecken-Generatoren (`sprawl.py`, `skybridges.py`) wurden vollstaendig entfernt.
- Spielbare Ausdehnung je Bezirk: `1.800 x 1.800 m` (**`3,24 km²`**, `bounds` -900..900) mit dreistufigem Gelaende
  (1 m im Stadtkern -260..260, 2 m in den Aussenquartieren -820..820, 4 m Horizontring mit 200 m Rand `terrain0..2.png`).
- **Tief modellierte vertikale Architektur (`tools/mmworld/kit.py`, `buildings.py`, `city.py`, `landmarks.py`, `tools/blender_hero_assets.py`):**
  Dichte Blockrandbebauung (`gap=0.14`, `setback=0.12`) mit **5–13 Stockwerken** (`20–47 m` Gebaeudehoehe),
  Spitzbogen-/Barock-Arkaden (`arcade=True`), profilierten Gesimsen, kannelierten Pilastern, gerahmten Fenstern mit
  transparentem BLEND-Glas, mehrstoeckigen Dachkronen (`spire`, `dome`, `turret`, `cupola`, `stack`), doppelt
  abgetreppten leuchtenden Fern-`SHELL`-Tuermen ab 7 Stockwerken (`CHUNK=160 m`), Bogen-Viaduktbruecken, begehbaren
  Himmelsbruecken (`skybridge`) sowie 10 in Headless-Blender 4.0.2 modellierten Monumental-Wahrzeichen (`86–115 m` hoch).
- **Kein Boden-Clipping:** `Terrain::enforce_clearances()` senkt das Gelaende unter Strassen, Plaetzen und
  Treppen streng monoton ab und stanzt unter jedem Gebaeudegrundriss Gelaende-Aussparungen (`material=255`).
- **100 % begehbar, keine unsichtbaren Waende, kein Feststecken an Kanten:**
  `WorldSim::moveActor` und `MeshCollision::resolveCapsule` nutzen stufenloses Stufensteigen (`STEP_UP_CLEARANCE`)
  und 3D-Wandgleiten ohne Frame-Rate-abhaengige Steigungsblockaden, ohne unsichtbare Aufzugs-/Portal-Zylinder und
  ohne `SEA_LEVEL`-Blockade auf Autorkarten; Gebaeudefundamente sparen Tuer- und Arkadenfelder aus und setzen
  buendige Eingangsrampen.
- **Sichtbare Innenraeume (`MMP2` + Kamera-Cutaway):** `props.bin` im Format `MMP2` speichert je Modul
  `building`-Index und `storey` (`STOREY_ROOF=127` fuer Dach/Krone). Betritt der Spieler ein Gebaeude, blendet
  `WorldStream` Dach und darueberliegende Stockwerke aus, `Game::updateCamera` fuehrt 3D-Kollisions-Raycasts
  innerhalb des aktuellen Stockwerks aus und `PBR_FS` (`u_cameraCutaway`) dithered im Sichtkegel verdeckende
  Wandstuecke weg.
- **Groesse je Karte (alle Gebaeude 100 % begehbar mit Tueren, Treppen und Moebeln, insgesamt 76.506 Gebaeude auf 22,68 km²; Stockwerke / Hoehe):**
  innenstadt (11.672 Gebaeude, bis 13 / 44,8 m), industriebezirk (12.926, bis 12 / 41,4 m),
  hafenviertel (9.889, bis 13 / 44,8 m), dietiefe (12.564, bis 14 / 48,2 m, 108 m tiefe Schlucht),
  wissenschaftsbezirk (10.959, bis 13 / 44,8 m), aussenbezirk (7.501, bis 13 / 44,8 m),
  atoxic (10.995, bis 12 / 41,4 m, 210 m hohe Megakaverne gegliedert in Das Reaktorium, Die Schmelze, Die Tiefe und Die Kaverne).
- **Eigene Bauwerke je Bezirk (von Hand in Blender modelliert, `tools/blender/city/<name>.py`, gemeinsame Formen in
  `city_kit.py`, Quelle `assets/models/city/<name>.blend`):**

  | Bezirk | Architektur | Dekoration |
  | --- | --- | --- |
  | Innenstadt | Senatspalast, Wassertor ueber dem Fluss | Kaiserkolonnade, Kaiserkutsche |
  | Industriebezirk | Walzwerk, Kohlenkipper, Wassertore am Kanal | Pfannenwagen, Rohrbruecke |
  | Hafenviertel | Handelskontor, Gezeitenuhr | Leviathangerippe, Netztrockengestell |
  | Die Tiefe | Laternenhaus, Schrotttempel | Leuchttor, Garkueche |
  | Wissenschaftsbezirk | Aetherrad-Halle, Rotunde des Wissens | Planetarium, Praeparatekuppel |
  | Aussenbezirk | Zehntscheune, Flurkapelle | Dampfmaeher, Erntewagen |
  | Atoxic | Schmelzkaskade, Archiv der Kaverne | Eindaemmungsspule, Kristalllaterne |

  Dazu je Bezirk zwei Ausstattungsstuecke zum dichten Bestuecken (gemeinsame geschlossene Formen wie Dauben, Saecke,
  Seile, Blaetter und Tuch in `tools/blender/city/dressing_kit.py`; Ursprung am Boden, Front wie alle Stadtstuecke):

  | Bezirk | Ausstattung | Leuchtet (Hoehe) |
  | --- | --- | --- |
  | Innenstadt | `newspaper_kiosk`, `fountain_bench_ring` (4,8 m Durchmesser) | Kiosklaterne (2,0 m) |
  | Industriebezirk | `tool_rack_workbench`, `coal_heap_barrow` | - |
  | Hafenviertel | `cargo_crate_stack`, `lobster_pot_pile` | - |
  | Die Tiefe | `scrap_heap_shrine`, `laundry_line_posts` (5 m breit) | Kerzen (0,1-0,9 m) |
  | Wissenschaftsbezirk | `telescope_stand`, `specimen_cabinet` | Glaeser und Kugel (1,0-2,6 m) |
  | Aussenbezirk | `milk_churn_cart`, `scarecrow_haystack` | - |
  | Atoxic | `crystal_sampler_station`, `filter_mask_stand` | Kristalle und Laterne (0,3-1,4 m) |

  Neues Stueck: Skript schreiben, mit `python -I tools/blender/city/<name>.py` ausfuehren (`MM_PREVIEW=<dir>` rendert
  eine Vorschau), den Namen in `HAND_MODELLED_ARCHITECTURE` oder `HAND_MODELLED_DECORATION` (`tools/mmworld/landmarks.py`)
  eintragen und im Bezirksskript mit `monument()` aufstellen.
- **Platzierungsregeln (`tools/districts/common.py`):** `monument()` sucht freien Grund neben Strassen, Plaetzen, Wasser
  und Nachbarn und dreht die Front zur Strasse; `arch_over_street()` stellt Tore laengs auf eine Strasse; `road_bridge()`
  schliesst Brueckenkoepfe mit Zufahrten an; `clipped_street()` endet an Plaetzen, Ufern und Stadtmauern; Strassen, die
  sich kreuzen, treffen sich auf einer Hoehe und sind im Wegenetz verbunden (`street_junctions`, `mmworld/city.py`).
- **Pruefung:** `python -I tools/validate_districts.py [bezirk ...]` prueft die geschriebenen Karten ohne Neubau (rund
  15 s fuer alle): Bauwerke auf Strassen oder ineinander, quer stehende Tore, schwebende oder versunkene Objekte,
  Haeuser und Strassen im Wasser, Bruecken und Strassen ohne Anschluss, Stufen an Kreuzungen, Steigungen ueber 30 %,
  Luftschiffe in Tuermen, Startpunkt ueber dem Boden, zerstoerbare Haeuser an der falschen Stelle. Nach jedem Bezirksbau ausfuehren.
- Tests in `tests/test_maps.cpp` pruefen Flaeche (`>= 3,0 km²`, `>= 1.750 x 1.750 m`), Gebaeudehoehe (`>= 22 m`),
  Wegenetz (`>= 12.000` Knoten), symmetrischen Transit, bezirksspezifische Flora, Wahrzeichen, Null-Boden-Clipping in
  Gebaeuden/Strassen, begehbare Tueren/Kanten ohne unsichtbare Waende sowie Innenraum-Kamera-Sichtbarkeit
  (`buildingContaining` & `MMP2`-Stockwerk-Tags).


## Boden, Hang und Marktplatz (Stand 2026-12)

- Strassen und Plaetze werden zuletzt gepflastert: Fahrbahn, Rinne, Bordstein, Gehweg, Schwellen auf steilen Gassen; Plaetze mit Randband
  und Kompassrose. Vor Haustueren unter Strassenhoehe ist der Bordstein abgesenkt.
- Steile Boeschungen aus Mauerwerk werden beim Schreiben der Karte zu Terrassen: 4 m hohe Stufen mit echten Mauern, Pfeilern, Abdeckung,
  Gehweg und Pflanzen. Zu Strassen, Haeusern und Ereignisplaetzen hin laufen die Mauern aus.
- Offener Boden (Wiese, Acker, Erde, Schotter, dunkler Fels) ist nie eben: `tools/mmworld/rolling.py` legt beim Schreiben der Karte flache Huegel und Mulden an, die vor Strassen,
  Haeusern, Ereignisorten, Wasser und Requisiten auslaufen. Darauf wachsen im Umkreis der Kamera Gras, Getreide, duerres Kraut oder leuchtende Triebe (`game/content/ground_cover.*`),
  nie auf Pflaster, unter Dielen oder im Wasser. In der Ferne faerben und formen Flecken und Schollen den Boden (`openGround`, shaders_pbr.hpp).
- Ferne Baeume (`trees_*.glb`) haben Stamm und runde Krone (`TREE_SHELLS`, export.py).
- Kleine Dinge am Hang (Kisten, Baenke, Karren ...) neigen sich mit dem Boden, Laternen, Baeume und andere aufrechte Dinge bleiben senkrecht und
  sitzen an der Talseite im Boden (`tools/mmworld/leaning.py`).
- Fugen richten sich nach den Kanten: Jede Mauerflaeche bekommt ganze Steinreihen, an Ecken laufen die Steine herum.
- Der Marktplatz der Innenstadt ist gefuellt (Obst, Toepfe, Brot, Blumen, Warenstapel, Kaffeetische). Alles zerbricht im Kampf mit dem Titan und
  wird danach wieder aufgebaut (`"kind": "inventar"` in `assets/districts/innenstadt.json`).

## Handmodellierte Hausteile (Stand 2026-12)
Die am haeufigsten gesetzten Baukastenteile stammen aus `tools/blender/houses/`: `chimneys.py` (Schornsteine aller zwoelf
Stile), `dormers.py` (Gauben aller Stile), `shopfronts.py` (`wall_shop_40`, `wall_door_40`, `wall_door_34` der neun Stile ohne
eigene Stadtfassaden) und `rug.py` (Teppich). Geschrieben werden sie mit dem Netz- und GLB-Schreiber des Baukastens, also mit
denselben Materialien und UV-Massstaeben wie die Nachbarwaende; `house_kit.py` enthaelt die gemeinsamen Formen,
`house_preview.py` rendert mit `MM_PREVIEW=<dir>` alt (git HEAD) neben neu. Namen, Ursprung, Aussenmasse und lichte
Oeffnungen sind unveraendert (die Tuerfluegel bleiben `door_leaf_l/r`), Karten muessen nicht neu gebaut werden.
`kit.is_hand_modelled` verhindert, dass der Baukasten sie ueberschreibt. Diese Teile haben keine eigenen LOD-Stufen; die
Sichtweite regelt wie bisher die Ebene des Eintrags in der Karte.
