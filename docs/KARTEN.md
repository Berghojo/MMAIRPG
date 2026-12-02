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

## Gewachsene Bezirke 3,5 x 2,5 km (Stand 2026-12)
- Jede der sieben Karten (`assets/maps/<id>/scene.json`, erzeugt von `tools/author_districts.py`) spannt jetzt
  3500 x 2500 m auf: `bounds` -1750..1750 (x) und -1250..1250 (z). Der handplatzierte Kern (Wahrzeichen, Bahnhoefe,
  Aufzuege, Plaetze) bleibt in der Mitte; `tools/mmworld/sprawl.py` laesst drumherum dichten Kern, Wohnviertel,
  Werksgelaende, Stadtrand und Natur wachsen (Ausfallstrassen, Ringe, Gassen, automatische Bruecken ueber Wasser und
  Schluchten in 36-m-Stuecken, Waelder bzw. in Atoxic Felspfeiler unter der Kavernendecke).
- Gelaende: `sprawl.landscape` (Huegel, Berge, Schluchten, Meer) blendet ab ~200 m in das Kernrelief; drei Kacheln
  (4 m ueber die ganze Karte, 2 m fuer den Stadtbereich, 1 m im Kern), `terrain0..2.png`.
- Groesse je Karte (Gebaeude / Wegpunkte, alle begehbar mit Innenraeumen): innenstadt 3003 / 40774,
  industriebezirk 3114 / 40903, hafenviertel 1555 / 21052, dietiefe 2884 / 39387, wissenschaftsbezirk 3234 / 43800,
  aussenbezirk 1897 / 23600, atoxic 2529 / 34158.
- Streaming: `WorldStream` laedt Aussenhuellen bis 240 m, Deko bis 170 m, Innenraeume bis 80 m; darueber zeichnen
  zusammengefasste Huellen (`SHELL`) je 64-m-Feld, Baeume als Huellen-Stellvertreter. Kollision nur mit Positionen,
  Requisiten in `props.bin` (zlib), Indizes 16 Bit wo moeglich.
- Minimap: `bakeAuthoredWorldMap` backt die ganze Karte auf hoechstens 2048 px (1,71 m/px).
- Test `Karten: gebaute Bezirke ueberspannen 3,5 x 2,5 km ...` prueft Ausdehnung, Wegenetz, Haustueren und dass jeder
  Bahnhof/Aufzug in der Zielkarte einen Rueckweg hat.
