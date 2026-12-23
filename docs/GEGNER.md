# Gegnerfraktionen

Gegner bestehen aus drei Teilen: einer Definitionsdatei `assets/enemies/<fraktion>.json`, Modellen unter
`assets/models/enemies/<fraktion>/` und benannten Animationen. Werte, Faehigkeiten, Lager, Beute und Auftraege aendern
sich allein durch die JSON-Datei; nach einem Neustart des Spiels gelten sie, ohne neu zu uebersetzen. Fehler in einer
Datei meldet das Spiel beim Start mit Fundstelle (`[Gegner] rustjack.json/enemies/lookout/...`), die betroffene Datei
wird nicht geladen.

Fertig ist die Fraktion **Rostbuben (Rustjack Scavengers)**, der vertikale Durchstich:

| Gegner | id | Stufe | Rang | Rolle |
|---|---|---|---|---|
| Schrottdieb | `junk_snatcher` | 2 | Gewoehnlich | lauert im Schrotthaufen, springt, wirft Schrott |
| Spaeher | `lookout` | 5 | Spezialist | haelt Abstand, wirft Signalkristalle, legt Fallen, alarmiert |
| Kesselbrecher | `boiler_bruiser` | 8 | Elite | Kesselschlag, Dampframme, Abdampf; Signatur Ueberdruckgebruell |
| Schrottbaron | `scrap_baron` | 10 | Boss | Kanone, Schrottmagnet in Kesselbruch; Signatur Ueberdruck; Phasen bei 66 % und 33 % |

Ihre vier Lager stehen im Aussenbezirk: Schrotthaufen am Feldrand (28, 192), Signalposten (112, 194), Kesselhof
(196, 226) und der Thron des Schrottbarons (264, 220).

## Definitionsdatei

- `faction`: `id`, `name`, `motto`, `levels`, `colour`.
- `items`: `id`, `name`, `kind` (`material`, `quest`, `gear`), bei `gear` `power` (Zuwachs der Ausruestungsstaerke).
- `loot`: `id`, `coins` [von, bis], `drops` mit `item`, `chance` (0..1), `count` [von, bis].
- `enemies`:

| Feld | Bedeutung |
|---|---|
| `id`, `name`, `level`, `rank` | `rank`: `common`, `specialist`, `elite`, `boss` |
| `archetype` | `melee`, `ranged`, `magic` |
| `model`, `scale`, `species` | GLB unter `assets/`, Groesse, Bewegungsstil (`human`, `ratfolk`, `automaton`) |
| `health`, `partyHealth` | Leben; Zuschlag je weiterem Gruppenmitglied in 60 m (0.6 = +60 %) |
| `damage`, `defense` | Grundschaden; Verteidigung senkt Schaden um `defense / (defense + 60)` |
| `poise` | Anteil des Lebens, der am Stueck verloren gehen muss, bis der Gegner zusammenzuckt |
| `walk`, `run` | m/s |
| `aggro`, `ambush`, `assist`, `leash` | Radien in m: bemerken, aus dem Versteck springen, Verbuendete rufen, Verfolgung ab Lagerplatz |
| `patrol` | `kind` `wander` (`radius`), `route` (`route`: Punkte relativ zum Lagerplatz) oder `guard`; `pause` [von, bis] |
| `preferred` | bevorzugter Kampfabstand [von, bis] |
| `respawn`, `xp`, `loot` | Sekunden, Erfahrung, Beutetabelle |
| `posture`, `light` | Koerperhaltung ueber der Grundanimation; Licht an einem Knochen |
| `attack` | Grundangriff, Felder wie eine Faehigkeit |
| `abilities` | bis zu 7 weitere Faehigkeiten |
| `phases` | Bossphasen: `below` (Lebensanteil), `banner`, `speed`, `damage`, `haste`, `cast` |

- Faehigkeit: `id`, `name`, `kind`, `anim`, `windup` (Ausholen in Sekunden, so lange ist die Warnung am Boden sichtbar),
  `cooldown`, `range`, `damage` (Faktor), dazu je nach Art:

| `kind` | Wirkung | Felder |
|---|---|---|
| `strike` | Schlag vor dem Gegner | `radius`, `angle` |
| `area` | Flaeche um den Gegner | `shape` (`circle`, `cone`, `ring`), `radius`, `inner`, `angle` |
| `leap`, `charge` | Sprung auf das Ziel / Sturm geradeaus | `travel`, `radius`, `distance` |
| `throw` | Geschosse | `missile` (`scrap`, `crystal`), `count`, `spread`, `speed` |
| `lob`, `barrage` | Bogenwurf / mehrere Einschlaege | `missile`, `travel`, `radius`, `count`, `spread` |
| `trap` | Schnappfallen zwischen Gegner und Ziel | `count`, `radius`, `duration` |
| `summon` | ruft Gegner | `summon`, `count`, `distance` |
| `rally` | staerkt Verbuendete | `radius`, `duration`, `guard`, `shield` |

  Ueberall moeglich: `slow` + `slowTime`, `knockback` (negativ zieht heran), `opener`, `minPhase`, `then` (Folgefaehigkeit), `signature`.
- `camps`: `id`, `name`, `map` (Kartenschluessel), `at`, `radius`, `props`, `spawns` (`enemy`, `at` relativ, `hidden` = lauert im Schrotthaufen).
- `quests`: `id`, `name`, `text`, `map`, `kill` oder `collect`, `count`, `camp` (Wegweiser), `after` (Vorgaenger), `xp`, `coins`, `power`.

Animationsnamen fuer `anim`: siehe `ANIMS` in `game/content/enemy_defs.cpp`; die Posen stehen in `game/sim/enemy_anim.cpp`.
Das Ausholen wird auf `windup` gestreckt, der Treffer liegt also immer auf dem Animationsschlag.

## Modelle

Ein Blender-Skript je Gegner unter `tools/blender/enemies/<fraktion>/` (`enemy_kit.py`, `enemy_materials.py`), Vertrag wie in
`docs/ASSET_PIPELINE.md`: 19 Grundknochen, dazu Mantel-, Schweif- und Sackknochen, Netze `LOD0..LOD2`. Alle Gegner einer
Fraktion teilen einen Atlas (Albedo, Normale, ORM, Glut), also ein Material und wenige Zeichenaufrufe.

| | LOD0 | LOD1 | LOD2 |
|---|---|---|---|
| Schrottdieb | 18 000 | 6 500 | 1 800 |
| Spaeher | 22 000 | 8 000 | 2 200 |
| Kesselbrecher | 24 000 | 8 500 | 2 400 |
| Schrottbaron | 28 000 | 9 500 | 2 800 |

    mm_charview --archetype 0 --naked --body-obj <verz>/b0.obj
    MM_REFERENCE_BODY=<verz>/b0.obj python tools/blender/enemies/rustjack/scrap_baron.py
    MM_PREVIEW=<verz> ...   # nur Vorschau rendern, vor dem Backen ansehen

## Ansehen und testen

    mmairpg --studio --gegner all --camera 0,-4,6.5
    mmairpg --studio --gegner scrap_baron --gegner-animation alle --camera 25,-1,9.6
    mmairpg --gegner lookout --gegner-animation schnappfalle
    mmairpg --map aussenbezirk --teleport 257,226 --party-size 1
    mmairpg --map aussenbezirk --simulate gegner --gegner boiler_bruiser --vorlauf 4
    mm_tests Gegner:

## Eine weitere Fraktion

1. Skripte unter `tools/blender/enemies/<fraktion>/`, Vorschau gegen das Konzeptblatt pruefen, backen.
2. Fehlende Posen in `enemy_anim.cpp` (`SkillAnim` nach `Count`, Zeiten in `classes.cpp`, Name in `ANIMS`).
3. `assets/enemies/<fraktion>.json` anlegen; der Lader nimmt jede Datei des Ordners.
4. `mm_tests Gegner:` und die Vorschaubilder oben.
