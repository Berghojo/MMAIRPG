# Verbuendete Bezirkswehren

Jeder Bezirk hat eine Wehr aus vier Einheiten, die den Helden bei Ereignissen und am Titanen beisteht. Sie kaempfen mit, sie gewinnen
nicht allein: Ihr Schaden haengt am Schaden der Helden, und Titan wie Bauteile faellen sie nie. Die Vorgabe ist die Design-Bibel
"Allied Defence Forces", die Zielbilder liegen als `docs/concept/verbuendete_<karte>.png`, die Bildtexte dazu in
[verbuendete_prompts.md](concept/verbuendete_prompts.md).

| Karte | Wehr | Linie | Spezialist | Helfer | Champion |
|---|---|---|---|---|---|
| Innenstadt | Die Siegeltraeger | Siegelgardist | Siegelprueferin | Stadtversorger | Siegelmeisterin Adelheid Voss |
| Industriebezirk | Die Schichtkeile | Vorschieber | Druckprueferin | Schichtflicker | Vorarbeiterin Berta Keil |
| Hafenviertel | Die Festmacher | Kaihalter | Trossenfaengerin | Segelflickerin | Kapitaen Knoten |
| Die Tiefe | Die Schachtlotsen | Gassenhalter | Fallenleserin | Wegweiserin | Mara Schachtlicht Rinne |
| Wissenschaftsbezirk | Die Nullminute | Messwart | Phasenvermesserin | Protokollantin | Professor Severin Null |
| Aussenbezirk | Die Trockenfurche | Furchenhalter | Grabenmeisterin | Kraeuterkundige | Muehlenmeisterin Hilda Korn |
| Atoxic | Die Letzte Leitung | Leitungswart | Sektortrennerin | Kuehlwart | Mutterventil |

Kapitaen Knoten (Ballonwinde) und das Mutterventil (vierbeinige Maschine) haben eigene Gestelle. Die uebrigen 26 stehen auf den Koerpern der
Stadtbewohner ([ZIVILKLEIDUNG.md](ZIVILKLEIDUNG.md)).

## Wann sie kommen

| Bereitschaft | Linie | Spezialist | Helfer | Champion |
|---|---|---|---|---|
| 0 | 2 | | | |
| 1 | 3 | einer von beiden | einer von beiden | |
| 2 (Anfang) | 4 | 1 | 1 | |
| 3 | 5 | 1 | 1 | manchmal, am Titanen immer; er ersetzt einen der Linie |

- In der Eskalation und am Titanen kommt ab Bereitschaft 2 einer der Linie dazu (hoechstens fuenf), am Titanen auch ein zweiter Spezialist.
- Nie stehen mehr als zwoelf auf einer Karte (`MOST_ALLIES`).
- Ein gewonnenes Ereignis hebt die Bereitschaft des Bezirks um eine Stufe, ein verlorenes senkt sie um eine. Ein Teilerfolg aendert nichts. Sie wird gespeichert.
- Am Titanen kommen sie an drei Haltepunkten seines Weges (20, 45 und 70 Prozent), auch wenn waehrend des Kampfes keine Ereignisse laufen.
- Faellt ein Champion, ruht er zehn Minuten. Er geht nie endgueltig verloren, und Verbuendete beleben keine Helden wieder.

## Wie sie kaempfen

- **Schaden auf Kredit** (`AllyLedger`): Nur ein Anteil des Heldenschadens steht ihnen zu. Gemessen sind es im Ereignis etwa 13 Prozent des Gesamtschadens (Ziel 12 bis 18).
  `EVENT_CREDIT_SHARE` und `TITAN_CREDIT_SHARE` sind mit 0,2 und 0,06 bewusst kleiner als in der Vorlage (0,25 und 0,087), weil die Startgutschrift dazukommt.
- **Zeichen**: Spezialisten legen eine Oeffnung auf einen Gegner. Die naechsten gewoehnlichen Treffer eines beliebigen Helden loesen sie ein, jede Klasse kann das.
- **Ohne Helden kein Angriff**: Steht kein Held mehr, ziehen sie sich zurueck.
- **Kein Hindernis**: Helden laufen durch sie hindurch.
- **Rufe**: dieselbe Zeile je Figur fruehestens nach 15 Sekunden, in der Gruppe 3 Sekunden Ruhe, der Champion hat Vorrang.

Im Bild sind ihre Zeichen elfenbeinfarbene Winkel mit dem Namen der Faehigkeit. Rot bleibt dem Titanen vorbehalten, Orange den Angriffen der Gegner.

## Dateien

| Was | Wo |
|---|---|
| Werte, Aussehen, Rufe, Ausruestung | `assets/allies/<karte>.json`, strenger Lader `game/content/ally_defs.*` |
| Person hinter der Figur | `game/content/ally_looks.*` (Champions sehen immer gleich aus, die uebrigen haengen am Startwert) |
| Aufgebot, Wege, Faehigkeiten, Zeichen | `game/sim/ally_roster.hpp`, `game/sim/ally_sim.cpp` |
| Bild, Maschinengestelle, Beschriftung | `game/ally_view.*` |
| Stoffteile an Koerper und Kleidung binden | `game/content/ally_gear.*` |
| Modelle | `tools/blender/allies/<wehr>.py` mit `ally_kit.py`, Ausgabe `assets/models/allies/<einheit>_<teil>.mmm` |
| Tests | `mm_tests Verbuendete` |

Ein Ausruestungsteil nennt `model`, `bone` und wahlweise `held`:

| `held` | Bedeutung |
|---|---|
| fehlt | fest am Knochen, modelliert in der Grundhaltung |
| `fitted` | Stoff: nimmt beim Laden die Gewichte der Kleidung darunter an und biegt sich mit |
| `grip` | Werkzeug in der Faust, modelliert im Rahmen der Hand |
| `plumb` | haengt oder steht senkrecht unter der Hand und folgt ihr nur beim Handeln |

`"bone": "ground"` stellt ein Geraet neben die Figur.

Die Modelle entstehen auf den angezogenen Koerpern. Nach Aenderungen an Koerpern oder Kleidung zuerst die Vorlagen neu schreiben:

```
mm_charview --verbuendete <ordner>
MM_ALLY_BODIES=<ordner> python -I tools/blender/allies/siegeltraeger.py
```

## Ansehen

```
mmairpg --studio --licht voll --showcase verbuendete --map hafenviertel --camera 0,5,4.7
mmairpg --map innenstadt --verbuendete 3 --vorlauf 6
mmairpg --map innenstadt --ereignis marktueberfall --selbstkampf --vorlauf 16
```

`--verbuendete-handeln` zeigt in der Reihe die dritte Faehigkeit. Im Spiel ruft Esc, Entwickler, "VERBUENDETE RUFEN" das volle Aufgebot.

## Vereinfacht oder offen

- Der Schadenskredit eines laufenden Trupps wird nicht gespeichert. Nach dem Laden beginnt er neu.
- Die Echomessung der Phasenvermesserin senkt den Umgebungsschaden um 10 Prozent, statt echte Echos vorherzusagen.
- In Friedenszeiten laufen keine eigenen Streifen der Wehr. Dort stehen weiter die Wachen der Stadt.
- Der in der Vorlage verlangte Erkennungstest auf 40 m mit Testpersonen steht aus.
- Eigene Klaenge haben sie noch nicht.
