# Weltereignisse: Bezirke, Titanen, Zerstoerung und Wiederaufbau

Zielbild: `docs/concept/weltereignisse.png`. Jede Karte ist ein Bezirk mit eigenem Takt. Er laeuft immer weiter, auch wenn niemand
dort ist und auch zwischen zwei Sitzungen (Spielstand).

## Die sechs Phasen

| Phase | Dauer (Minuten) | Was passiert |
| --- | --- | --- |
| `normal` | 180 bis 360 | Alltag, kleine Ereignisse, deren Ausgang Folgen hinterlaesst |
| `escalation` | 5 bis 10 | Vorzeichen, mehr Gegner, Bewohner bleiben weg, die Folgen verkuerzen oder verlaengern die Phase |
| `encounter` | 15 bis 25 | Der Titan steigt auf |
| `aftermath` | 15 bis 30 | Truemmer, Verletzte, je nach Sieg oder Niederlage andere Ereignisse |
| `reconstruction` | 45 bis 90 | Bauwerke wachsen sichtbar zurueck, Spieler helfen und beschleunigen |
| `restored` | 15 bis 30 | Fest, Haendler, danach wieder Alltag |

Alle Werte stehen in `assets/districts/<karte>.json` (`phases`), ein Fehler in der Datei wird beim Laden mit Pfad gemeldet.

## Die Titanen

| Bezirk | Titan | Schwachstellen | Geraete | Anzeige | Haeuser im Kampfgebiet |
| --- | --- | --- | --- | --- | --- |
| Innenstadt | Erzbischof der Schwarzen Messe | Seelenschrein | Bannglocke | Verderbnis | 14 |
| Industriebezirk | Der Schmiedeherr | Hitzeleitung, Blasebalg | Kuehlventil | Hitze | 14 |
| Hafenviertel | Der Himmelsadmiral | Himmelsanker, Geschuetzwinde | Stoerfeuer | Belagerung | 14 |
| Die Tiefe | Der Schrottbaron | Schrottgenerator, Thronkette | Notausschalter | Schrottberg | 14 |
| Wissenschaftsbezirk | Der Chronophagen-Monarch | Zeitriss | Taktgeber | Zeitverlust | 14 |
| Aussenbezirk | Der Hueter des Moores | Wurzelknoten, Sporenherz | Entwaesserungsschieber | Ueberwucherung | 11 |
| Atoxic | Die Reaktorkathedrale | Verdorbenes Kernventil, Ueberlader | Kuehlkreis | Kernhitze | 0 |

- Ein Titan ist rund 80 m gross und steht bis zu den Hueften im Boden; er ragt ueber die Daecher und ist von weitem zu sehen. In Atoxic ist
  es die Reaktorkathedrale selbst.
- `anchors` sind seine Standorte. Mit jeder Kampfstufe (`stages[].anchor`) watet er zum naechsten: Warnkreise zeigen den Weg, und jedes Haus,
  das er beruehrt, stuerzt ein.
- Der Angriff `raze` zielt auf das naechste stehende Haus und laesst Truemmer in Richtung des Platzes regnen.
- Solange Schilde (`shield`) stehen, nimmt er kaum Schaden (`guarded`), Heiler (`mender`) heilen ihn, Waffen (`weapon`) schalten Angriffe frei.
  Zerstoerte Teile kommen nach `reform` Sekunden wieder. Geraete senken den Druck; ist die Druckanzeige voll, ist der Kampf verloren.
- Warnzeichen unterscheiden sich in Form und Muster, nicht nur in der Farbe.
- Leben und Schaden wachsen mit der Gruppe (`partyHealth`). Sieg, Niederlage und Zeitablauf richten verschieden viel Schaden an.

## Bauwerke und Haeuser

`structures` kennt zwei Arten, beide mit den Zustaenden heil, beschaedigt, schwer beschaedigt, zerstoert, im Bau, wiederhergestellt:

1. `model`: gesetzte Bauwerke mit eigenen Modellen je Zustand (`tools/blender/structures/<bezirk>.py`, Endungen `_intact` ...).
2. `building`: ein **echtes Haus der Karte** (Name aus `scene.json`) oder ein Wahrzeichen (`prop_<name>`). Der Renderer schneidet es an einer
   gezackten Bruchkante ab (`RuinCut`, `RUINS` in `shaders_pbr.hpp`), die Kollision oberhalb der Ruine verschwindet, Bewohner fliehen, Tueren sind zu.
   `rubble` sind die Schutthaufen, `scaffold` die Gerueste, `ruin` die Kollision der Ruine.

Die Truemmermodelle baut `tools/blender/structures/titan_parts.py`. Hoechstens 24 Haeuser sind gleichzeitig angeschnitten (`MAX_RUINS`).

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

`--weltzeit <x>` laesst die Bezirke schneller laufen. Im Spiel oeffnet **O** die Weltlage. Tests: `mm_tests "Bezirke: "`, `"Koloss: "`, `"Ereignisse: "`.
