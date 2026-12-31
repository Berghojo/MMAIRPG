# Weltereignisse: Bezirke, Titanen, Zerstoerung und Wiederaufbau

Zielbild: `docs/concept/weltereignisse.png`. Jede Karte ist ein Bezirk mit eigenem Takt. Er laeuft immer weiter, auch wenn niemand
dort ist und auch zwischen zwei Sitzungen (Spielstand).

## Die sechs Phasen

| Phase | Dauer (Minuten) | Was passiert |
| --- | --- | --- |
| `normal` | 180 bis 360 | Alltag, kleine Ereignisse, deren Ausgang Folgen hinterlaesst |
| `escalation` | 5 bis 10 | Vorzeichen, mehr Gegner, Bewohner bleiben weg, die Folgen verkuerzen oder verlaengern die Phase |
| `encounter` | 34 bis 36 | Der Titan zieht durch die Stadt zu seinem Ziel |
| `aftermath` | 3 bis 6 | Truemmer, Verletzte, je nach Sieg oder Niederlage andere Ereignisse |
| `reconstruction` | 12 bis 20 | Bauwerke wachsen sichtbar zurueck, Spieler helfen und beschleunigen |
| `restored` | 15 bis 30 | Fest, Haendler, danach wieder Alltag |

Alle Werte stehen in `assets/districts/<karte>.json` (`phases`), ein Fehler in der Datei wird beim Laden mit Pfad gemeldet.

## Die Titanen

| Bezirk | Titan | Hoehe | Fortbewegung | Start | Ziel |
| --- | --- | --- | --- | --- | --- |
| Innenstadt | Malachar, Erzbischof der Schwarzen Messe | 112 m | schwebender Prunkaltar | Domhoehe | Senatsplatz |
| Industriebezirk | Ferrum, der Schmiedeherr | 104 m | zwei Kolbenbeine | Grosse Giesserei | Dampfzentrale |
| Hafenviertel | Aetherion, der Himmelsadmiral | 108 m | schwebende Kommandobarke | Luftschiffmole | Zollturm |
| Die Tiefe | Gildrax, der Schrottbaron | 87 m | vierbeiniger Laufthron | Schrottthronhalle | Zentrale Siedlung |
| Wissenschaftsbezirk | Aeon, der Chronophagen-Monarch | 111 m | schwebt im Ringwerk und springt durch Portale | Sternwarte | Grosse Weltuhr |
| Aussenbezirk | Mossgrave, Hueter des Moores | 95 m | zwei Wurzelbeine | Altes Moor | Dorfanger |
| Atoxic | Sanctum-09, die Reaktorkathedrale | 114 m | Kriecher auf vier Beinen | Reaktorkathedrale | Hauptverteilerkammer |

- Zielbilder: `docs/concept/titan_*.png` (fuer die Reaktorkathedrale gibt es keins). Modelle: `tools/blender/titans/<name>.py`, gebaut wird mit
  `python -I tools/blender/titans/<name>.py` nach `assets/models/titans/`. Jede Figur besteht aus starren Teilen; `figure` in der Bezirksdatei
  haengt sie aneinander (Gelenk = Ursprung), `titan_figure.*` bewegt sie, `titan_legs.*` beugt Ober- und Unterschenkel zum aufgesetzten Fuss.
- Jeder Angriff eines Titanen hat eine eigene, langsame Bewegung in `assets/anims/titans/<titan>.json` (`game/content/titan_motion.*`): langes Ausholen,
  Schlag genau bei 0 Sekunden, schweres Ausschwingen. Folgeschlaege liegen `SLAM_GAP` Sekunden auseinander. Ansehen mit `--titanprobe <grad>[,<meter>[,<hoehe 0..1>]]`.
- Jeder Angriff hat ein eigenes Bild in `assets/effects/titans/<titan>.json` (`game/content/titan_effects.*`): Kraft sammelt sich am schlagenden Teil, ein Geschoss fliegt oder faellt, der Einschlag und was liegen bleibt.
  Ansehen mit `--titanprobe 12,24,0.32 --titanschlag <angriff|alle>`, jeden Titanen allein auf leerem Feld mit `--simulate arena-titan --titan <bezirk>`.
- Die getroffene Flaeche traegt das Zeichen des Titanen in seiner Farbe (`boden`), Vorlagen sind `docs/concept/titan_angriffe_*.png`. Was hell gefuellt ist, ist gefaehrlich; die blasse Scheibe darunter (`scheibe`) schadet nicht.

  | Titan | Leitangriff | So weicht man aus |
  |---|---|---|
  | Malachar | Rad der Schwarzen Messe: acht Karten, dann die Luecken | in eine Luecke stellen, nach dem Schlag auf eine getroffene Karte wechseln |
  | Ferrum | Ambossfaust: Schlag und drei Druckwellen nach aussen | nach der ersten Welle nach innen laufen |
  | Gildrax | Bahnen der Pfaendung: vier Bahnen im Kreuz, dann schraeg dazwischen | neben der Bahn stehen und einmal wechseln |
  | Aetherion | Sturmbahnen: vier drehende Windbahnen, die nach aussen stossen | mit der Drehung laufen |
  | Mossgrave | Wurzelfurchen: gewundene Bahnen, aus denen Wurzeln brechen | der Kruemmung nach aussen ausweichen |
  | Aeon | Die Uhrzeiger: ein langer und ein kurzer Zeiger | hinter dem kurzen Zeiger bleiben |
  | Sanctum-09 | Licht der Fensterrose: ein Kegel, der hin und her schwingt | auf die Seite wechseln, die er gerade verlaesst |
- Jeder Titan hat einen eigenen Auftritt von 12 Sekunden (`assets/entrances/<titan>.json`, Bewegung `auftritt`): Schmiedeherr, Hueter und Baron brechen aus dem Boden, der Erzbischof steigt aus einem Seelenlicht, Admiral und
  Monarch kommen vom Himmel, die Kathedrale steht auf. In dieser Zeit greift er nicht an und ist unverwundbar. Wer lebend in der Naehe ist, sieht ihn als Zwischensequenz; Leertaste, ein Menue oder ein Treffer beenden sie.
  Ansehen mit `--bezirksphase encounter` ohne `--vorlauf`.
- Solange Schilde (`shield`) stehen, nimmt er kaum Schaden (`guarded`), Heiler (`mender`) heilen ihn an den Haltepunkten, Waffen (`weapon`)
  schalten Angriffe frei. Zerstoerte Teile kommen nach `reform` Sekunden wieder. Geraete senken den Druck. Nur am Ziel kann die Druckanzeige den
  Kampf verlieren.
- Schreine und andere Bauteile sind im Boden verwurzelt und wandern **nicht** mit: Bricht der Titan auf, versinken sie und wachsen sofort an seinem
  naechsten Halt wieder heraus, mit demselben Schaden wie zuvor (`rootPart`, `colossalStop`). Wer vorauslaeuft und sie dort bricht, bevor er ankommt, empfaengt
  ihn ungeschuetzt; das zaehlt als Teilnahme und loest keine Frist aus (`heroesAtColossus`).
- Ausgaenge: unterwegs besiegt (`Repelled`), am Ziel besiegt (`Won`), Ziel verloren (`Lost`), Zeit abgelaufen (`Expired`). Jeder richtet anders
  viel Schaden an und fuehrt zu anderem Lohn und Wiederaufbau.
- Ein begonnener Kampf ruht nie: Hat ein Held den Titanen getroffen und ist 90 Sekunden lang kein lebender Held mehr in seiner Naehe
  (`DESERTION_SECONDS`), ist der Kampf verloren (`Lost`), auch nach einem Kartenwechsel. Hat ihn noch niemand getroffen, zieht er weiter.

- Wer sich dem Titanen wieder naehert, haelt die Frist an: Sie beginnt neu, sobald ein Held ihm mindestens 5 m naeher
  kommt als zuvor. Was der Titan selbst laeuft, zaehlt weder fuer noch gegen ihn; blosses Umherstreifen zaehlt nicht. Auch ein Held im
  Luftabwurf haelt sie an.

## Rueckkehr nach dem Tod: der Luftabwurf

Ein gefallener Held kommt nach 4 Sekunden an einem festen Punkt des Bezirks vom Himmel (`airDrops` in
`assets/districts/<karte>.json`: `id`, `name`, `at`). Es ist der naechste Punkt zum Ort des Todes; waehrend ein Titan
kaempft, nur einer, der mindestens 110 m von ihm entfernt und nicht sein naechster Halt ist.

- Er faellt aus 150 m baeuchlings im Sturzflug (hoechstens 34 m/s), die Bewegungstasten steuern den Landeplatz. Unter
  einer Decke beginnt der Fall dicht darunter; ist zu wenig Platz, steht der Held gleich am Boden.
- **Leertaste halten** zuendet den Schub, der Koerper schwingt aus dem Sturzflug in die Fluglage. Wer nichts tut, wird
  kurz vor dem Boden von selbst abgefangen und sinkt sanft.
- Der Schub bremst einen Fall mit 85 m/s2 und traegt mit 46 m/s2 nach oben (Schwerkraft 22): Aus vollem Sturz faengt er
  in gut einer halben Sekunde ab.
- Im Sturzflug ist der Held kein Ziel. Gefallene Gefaehrten stehen wie bisher nach 8 Sekunden beim Anfuehrer wieder
  auf, aber erst, wenn er gelandet ist oder fliegt.
- Ansehen: `--simulate abwurf`, mit `--vorlauf <sekunden>` fuer einen spaeteren Augenblick.

## Der Weg durch die Stadt

`colossus.route` ist ein Netz aus fuenf oder sechs Knoten mit 9 bis 16 Strecken. An jeder Kreuzung waehlt der Titan gewichtet und mit dem Seed
der Welt: `needs` sperren eine Strecke (`sperre_<knoten>`), `influences` machen sie unbeliebter (`barrikade_<knoten>`) oder beliebter
(`lockung_<knoten>`), beides setzen Ereignisse der Spieler. Er besucht keinen Knoten zweimal, nimmt nur Strecken, von denen das Ziel noch in `longest` Metern
erreichbar ist, und bricht auf einem Notweg durch, wenn alles gesperrt ist. Ein Knoten hat seinen Kampfplatz (`field`), Orte fuer die Bauteile
(`parts`), Breite und Hoehe und Haltezeit. `way` ist die Linie des Titanen, `trail` der Fussweg der Helden daneben.

Unterwegs kaempft er weiter: jeder Tritt trifft (`stomp`), die Spur (`wake`) bleibt als Gefahr liegen, im Takt von `bombardGap` faellt ein Haus, und alles,
was in `girth` Metern an der Linie steht, stuerzt ein, wenn er vorbeikommt.

## Die drei Kampfzonen

Erhebt sich der Titan, scheitern alle laufenden Ereignisse in seiner Naehe (`yieldToColossus`, event_sim.cpp), und dort beginnt bis zum Ende des Kampfes kein neues. Mehr als 300 m von ihm und
seinem bisherigen Weg entfernt (`troubledPlaces`, `CITY_LIFE_GOES_ON`) geht der Alltag weiter: Leute auf der Strasse und die Ereignisse der normalen Phase. `events` der Phase
`encounter` steht in allen Bezirken auf 0. Die Kampfereignisse selbst sind noch da und lassen sich mit einem Wert ueber 0 wieder zuschalten; der Rest dieses Abschnitts
beschreibt sie.

Dann laufen rund um den Titanen mehrere Ereignisse zugleich: vor ihm (`front`: sperren, raeumen, locken), bei ihm (`active`: Teile, Geraete, Druck) und
hinter ihm (`rear`: retten, loeschen, bergen). Alle 45 bis 90 Sekunden kommt eine neue Gelegenheit. `when` prueft Leben, ob er schon am Ziel ist, und die Zahl der Ruinen, `scaling` passt Menge
und Zeit an die Zahl der Helden an, `followUps` ruft je nach Ausgang das naechste, und was gerade lief, kommt seltener. Jedes Ereignis kennt Erfolg, Teilerfolg, Fehlschlag und Zeitablauf (`success`, `partial`, `failure`,
`timeout`). Der Lohn richtet sich nach dem eigenen Anteil; wer nur dabeisteht, geht leer aus.

Was gerade zu tun ist, sagt `game/sim/objective_guide.*`: ein Satz oben in der Mitte (Ereignis, an dem der Held steht, sonst der Titan), eine Wegmarke mit
Entfernung zum naechsten offenen Ziel, auch am Bildrand, und ein Kreis am Boden, wo man stehen muss. Der Satz folgt dem Augenblick (hingehen, Gegner vertreiben, E druecken).
Ein kleines rotes Zeichen steht nur ueber dem, was sich gerade beschaedigen laesst: stehende Bauteile und der naechste Fuss des ungeschuetzten Titanen (`titanPartAttackable`, `attackableTitanFoot`). Gewoehnliche Gegner tragen keines. Dazu liegt ein duenner roter Ring um den Boden des Ziels, ebenso um den gerade anvisierten Gegner. Fliegende Gegner und schwebende Titanen werfen einen dunklen Schatten auf den Boden unter sich (`ground_marks.*`).
Ist kein Ereignis nah, zeigt eine Wegmarke zum naechsten in `ANNOUNCE_RANGE`. Eine neue Art von Aufgabe (`EventGoal`) braucht dort ihren Satz.

Jedes Ereignis spielt an echten Dingen der Karte: `things` nennt die Arten (Kessel, Brunnen, Laternen, Kisten ...), `towards` das Ziel von Fuhren und Lieferungen. `mm_eventsites` sucht dafuer freie, erreichbare Plaetze im
ganzen Bezirk, `tools/place_events.py` schreibt sie mit den gefundenen Dingen (`fixtures`) in die Datei. Steht das Ding schon da, stellt das Ereignis kein zweites daneben (`statt` in `event_props.json`).

Gefochten wird gegen gemischte Trupps: Aus einer Welle (`waves`) werden 8 bis 16 leichtere Gegner (hoechstens 24 je Ereignis, 48 je Karte zugleich). Die Haelfte sind die
Gegner der Welle, die andere Haelfte gewoehnliche und besondere Gegner aller Fraktionen, die auf der Karte zu Hause sind; ab der zweiten Welle fuehrt ein Elitegegner mit.
Sie tauchen an den Zugaengen des Ortes auf (`entries`). Zusammen bedrohen sie das Ziel und zahlen so viel wie die wenigen, fuer die sie stehen (`EnemyState::mass`); nach dem
Sieg bricht ihr Rest zusammen. Diebe (`chase`) und empfindliche Ladung (`gentle`) kommen allein.

Jedes ungeloeste Ereignis hat einen Preis. Nennt die Datei keinen (`failure`, `timeout`), gilt der uebliche (`usualPrice`, `event_defs.cpp`): im Kampf
waechst der Druck, im Alltag und in der Eskalation die Gefahr, Nachwehen und Wiederaufbau dauern laenger (hoechstens die laengste Dauer der Phase), das Fest endet
frueher. Weggehen haelt die Uhr eines begonnenen Ereignisses nicht an, und wer die Karte wechselt, gibt es verloren.

`townsfolk` je Phase ist der Anteil der Bewohner, der in der Stadt bleibt (`TownMood::residents`); die uebrigen gehen nach Hause. Das gilt nur rund um den Titanen und seinen Weg, weiter weg bleiben alle (`NpcSim::residentsAt`). Bewohner fliehen vor dem Titanen und koennen sterben, Stadtwachen ruecken in Trupps an und fallen (`npc_battle.cpp`). Im Wiederaufbau entstehen Baustellen nur dort, wo wirklich
etwas zerstoert wurde (`reconstruction.cpp`).

| Begriff aus dem Auftrag | im Code |
| --- | --- |
| BossRouteGraph | `game/content/boss_route.*` |
| DynamicRouteEvaluator, BossNavigationController | `game/sim/boss_navigation.*` |
| BossLocomotionController | `game/sim/colossal_walk.cpp`, `game/content/titan_legs.*`, `titan_figure.*` |
| MovingEncounterZoneManager, EventZoneController | `MovingEncounterZoneManager` in `boss_navigation.*` |
| DistrictEventDirector, MovingEventDirector | `game/sim/event_sim.cpp` |
| EventTriggerEvaluator, EventChainManager, DynamicEventScaling (`EventScale`), SharedObjectiveTracker | `game/sim/event_orchestration.*` |
| BossRouteInfluenceSystem | Flaggen der Ereignisfolgen, gelesen von `DynamicRouteEvaluator` |
| EnvironmentalDestructionSystem | `game/sim/district_world.*`, `sector_collision.*`, `game/district_view.cpp` |
| DynamicReconstructionGenerator | `game/sim/reconstruction.*` |
| ContributionTracker, ContributionRewardManager | `Contribution` in `district_world.*`, `EffortShare` in `event_orchestration.*` |
| WorldStatePersistence | `DistrictWorld::write` / `read`, `event_store.cpp`, `save_game.*` |

## Stationen des Titanen

An einem Halt verliert der Titan hoechstens einen Teil seiner Lebenspunkte (`stationShare`), dann zieht er weiter. Kampf und Ereignis wechseln sich ab: An manchen Halten ist er unverwundbar, und nur das geloeste
Ereignis kostet ihn Leben (`trialShare`, hoechstens `TRIAL_SECONDS`). Der letzte Halt ist immer ein Kampf. Sind seine Wachen gefallen, kniet er still am Platz und laesst sich auch im Nahkampf treffen (`openSeconds`).
Was er beruehrt, stuerzt ein.

## Was man bei Ereignissen sieht und anfasst

- **Kreise** (`GroundMarker::Workplace`): Arbeit 9 m, Bewachen und Geleit 13 m, Tanzen 10 m (`event_reach.hpp`). Der Rand fuellt sich mit dem Fortschritt. Stehen Gegner darin, wird er rot, und es geht halb so schnell voran
  (`CONTESTED_PACE`), aber es geht voran: Gekaempft wird im Kreis.
- **Anfassen mit E** (`WorldSim::nearbyHandle`): Ventile und Hebel stellen, Lasten aufheben, Leute mitnehmen, bei der Arbeit anpacken (1,5 s Vorsprung je Druck), Wagen und Bewachtes flicken.
  Mitspieler, die der Rechner fuehrt, heben Lasten von selbst auf.
- **Dinge** (`assets/effects/event_props.json`, `event_props.*`, gezeichnet in `game/event_scene.cpp`): Das Wort am Marker bestimmt, was dort steht, wahlweise mit Aufgabe davor (`"defend:STUETZE"`). `stufen` sind Modelle vom
  Anfang bis fertig (Schutt wird weniger, die Barrikade waechst), `teile` bewegen sich (Handrad, Hebel, Wagenrad), `leute` arbeiten, gehen mit oder ducken sich. Ein Ereignis kann ein Ding auch mit `prop` nennen;
  alles andere in `prop` ist ein Modell ohne Zustand. Die Modelle baut `tools/blender/city/event_pieces.py`.
- Ein neues Wort braucht einen Eintrag oder ein `prop` (Test 'jede Stufe zeigt etwas'), und kein Ort darf auf einem Dach liegen (Test 'keines steht auf einem Dach').

## Zahlen zum Kampf

Eine Botgruppe aus fuenf unverwundbaren Helden braucht fuer einen ganzen Zug je nach Bezirk etwa 10 bis 20 Minuten. Das misst nur Weg und Dauer, nicht die Schwierigkeit fuer Menschen.

## Bauwerke und Haeuser

`structures` kennt zwei Arten, beide mit den Zustaenden heil, beschaedigt, schwer beschaedigt, zerstoert, im Bau, wiederhergestellt:

1. `model`: gesetzte Bauwerke mit eigenen Modellen je Zustand (`tools/blender/structures/<bezirk>.py`, Endungen `_intact` ...).
   `"kind": "inventar"` sind Marktstaende, Karren und Tische: Sie zerbrechen und erstehen neu, brauchen aber keinen Hof (`yard`) und werden nie Ereignisort.
2. `building`: ein **echtes Haus der Karte** (Name aus `scene.json`) oder ein Wahrzeichen (`prop_<name>`). Der Renderer schneidet es an einer
   gezackten Bruchkante ab (`RuinCut`, `RUINS` in `shaders_pbr.hpp`), die Kollision oberhalb der Ruine verschwindet, Bewohner fliehen, Tueren sind zu.
   `rubble` sind die Schutthaufen, `scaffold` die Gerueste, `ruin` die Kollision der Ruine.

`material` (`stone`, `metal`, `wood`, `glass`) nennt, wie ein gesetztes Bauwerk klingt, wenn man es trifft; ohne Angabe Metall, bei `inventar` Holz, bei Haeusern Stein.

Angriffe der Titanen reichen 85 bis 95 m weit und reissen ein, was sie ueberstreichen: `destruction` wirkt auf jedes Haus, dessen Grundriss die Flaeche beruehrt (100 = ganz). `wake` (halbe Breite in Metern) pfluegt zusaetzlich eine Schneise
vom Einschlag weiter vom Titanen weg bis an `reach` (`wakeBeyond`) und laesst den Schlag 1,6-mal so weit auf Haeuser wirken wie auf Helden; Helden trifft nur die angezeigte Flaeche. Haeuser fallen der Reihe nach, die naechsten zuerst.
Einreissbar ist nur, was in `structures` steht: nach einer groesseren `reach` oder einem neuen Halt `python tools/titan_outline.py --write` laufen lassen.

Die Truemmermodelle baut `tools/blender/structures/titan_parts.py`. Hoechstens 160 Haeuser sind gleichzeitig angeschnitten (`MAX_RUINS`).

## Themen der Angreifer

Ein Ereignis, eine Stufe (`stages`) oder eine Welle (`waves`) kann `"theme"` nennen; die naehere Angabe gewinnt. Eine
unbekannte Kennung lehnt der Lader ab. Die Themen selbst stehen in `assets/enemies/themes.json` (siehe
[Gegnerfraktionen](GEGNER.md)). Entschieden wird im Sim beim Aufstellen der Welle, ohne Zufall und ohne Sonderfaelle im Code.

| Thema | Ereignisse |
|---|---|
| `sporen` | Sporenbruch, Gegengift, Bohrkern (Atoxic); Moor, Wucherung, Pilzbefall, Pilze eindaemmen, Wurzeln im Brunnen, Ranken roden (Aussenbezirk); Eingelegte Pilze (Die Tiefe) |
| `dampf` | Kuehlkreislauf, Kuehlpumpen, Ueberlast (Atoxic); Kesseldruck, Dampfventile, Ueberdruck (Industriebezirk); Rohrbruch (Innenstadt); Frische Luft, Was klappert da (Die Tiefe) |
| `glut` | Heisse Bauteile (Atoxic); Funkenflug, Ofen, Schlackenwagen, Ofensturz (Industriebezirk) |
| `kult` | Schwarze Kerzen, Kultversammlung, Pilgerzug, Prozession, letztes Ritual (Innenstadt); Lichter der Tiefe |
| `maskerade` | Maskenball, Staatskutsche (Innenstadt) |
| `zeit` | Zeitriss, Anomalien, Restrisse, gestohlene Minute, Echos, Stunde Null (Wissenschaftsbezirk) |
| `entern` | Entern am Kai, Ladung retten, Leuchtfeuer, Alle Mann vom Kai, Haken loesen (Hafenviertel) |
| `diebe` | Gurkendieb, Schutzgeld, gestohlene Teile, Zahnraddieb, Seekartendieb, Kohlendieb, Eisendiebe, Suppendieb |

## Folgen

Ereignisse in `assets/events/<karte>.json` koennen `phases`, `needs`, `success` und `failure` haben. `flags` merken sich den Ausgang, `influences` des
Titans lesen sie (weniger Druck, weniger Beschwoerungen, mehr Schaden), `repair` und `damage` treffen Bauwerke. Wer mithilft, sammelt Beitrag
(Kampf, Reparatur, Rettung, Lieferung); der Lohn wird je Zyklus genau einmal ausgezahlt.

## Netz

Der Server rechnet, `CombatClient::followDistricts` uebernimmt. Wer spaeter dazukommt, bekommt den ganzen Weltzustand (`DistrictBrief`). Es gibt
weiterhin nur die simulierte Verbindung aus `combat_net.*`, keine Sockets.

## Ausprobieren

```
mmairpg --map innenstadt --bezirksphase encounter
mmairpg --map hafenviertel --bezirksphase aftermath --zerstoerung 1
mmairpg --map innenstadt --bezirksphase reconstruction --zerstoerung 1 --weltzeit 60
mmairpg --ui welt
```

Im laufenden Spiel (nur fuer Entwickler, kein Eintrag in der Steuerung):

- **Strg+B** weckt den Titanen des Bezirks und stellt dich vor ihn. Laeuft der Kampf schon, bringt es dich zu ihm zurueck.
- **Strg+Umschalt+B** springt in die naechste Phase: Alltag, Vorboten, Kampf, Truemmer, Aufbau, Wiederhergestellt.

Beides wird gespeichert wie jeder andere Fortschritt; mit `--spielstand test.json` bleibt der eigene Spielstand unberuehrt.

`--weltzeit <x>` laesst die Bezirke schneller laufen. Im Spiel oeffnet **O** die Weltlage. Tests: `mm_tests "Bezirke: "`, `"Koloss: "`, `"Wegenetz: "`, `"Kampfzonen: "`, `"Ereignisse: "`.

## Was ein Ereignis hinterlaesst

Jedes Ereignis veraendert die Welt fuer einige Minuten, ob gewonnen, halb geschafft oder verloren.

| Ausgang | Spur | Wirkung |
| --- | --- | --- |
| gewonnen (Wagen, Lasten, Einfangen) | `fest` | Leute feiern, wer dort steht, heilt langsam |
| gewonnen (Ventile, Arbeiten) | `instandgesetzt` | Anlage laeuft, Dampf und Energie fuellen sich schneller |
| gewonnen (Verteidigen, Jagen) | `gesichert` | Wachen stehen dort, in 45 m Umkreis lagern keine Gegner |
| verloren, je nach Thema und Aufgabe | `feuer`, `dampf`, `sporen`, `fluch`, `zeitriss`, `truemmer`, `lager` | Schaden, Bremse oder Energieverlust, aber nie toedlich |

Gab es Angreifer, nimmt ihre Fraktion den Platz ein: Banner und Umbauten haengen an den Haeusern, die Fassaden tragen ihre Farbe. Ihre Leute laufen dort
Streife und zwingen Bewohner zur Arbeit. Sie greifen erst an, wenn man einen von ihnen angreift. Sind sie geschlagen, fallen die Zeichen, die Bewohner jubeln
und es gibt Kronen und Erfahrung. Ein eigener Schluessel `"trace"` in `success`, `partial`, `failure` oder `timeout` waehlt eine andere Spur.
Ansehen: `--ereignisspur <art> --vorlauf 20 --camera 200,16,16`.
