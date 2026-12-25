# Entwicklung der Faehigkeiten

Jede der 20 Klassenfaehigkeiten hat drei Richtungen mit je drei Raengen. Punkte lassen sich frei auf alle Richtungen
verteilen: 64 Kombinationen je Faehigkeit, ohne dass eine davon als eigene Faehigkeit im Code steht. Jede Kombination
wird aus der Grundfaehigkeit und den gewaehlten Raengen zusammengesetzt.

## Im Spiel

**K** oeffnet die Werkstatt: links der Baum (Klick plant einen Rang oder nimmt ihn zurueck, **R** baut ein, **Q** verwirft,
**X** setzt zurueck, **1** bis **5** oder Tab waehlt die Faehigkeit), rechts oben ein leerer Vorfuehrraum mit einer Uebungspuppe und der echten
Faehigkeit, darunter Erklaerung, Bewegung und Wirkung (gruen = kaeme dazu). Ein Treffer schliesst das Fenster.
Farbige Punkte am Symbol zeigen eingebaute Raenge. Jede Klasse hat ihr eigenes Punktebudget.

## Dateien

| Datei | Inhalt |
|---|---|
| `assets/abilities/<klasse>.json` | Grundfaehigkeit (Bewegung, Zeiten, Marken, Werte) und ihre Richtungen |
| `assets/abilities/balance.json` | Startpunkte, Punkte je Stufe, Kosten je Rang, Preis des Zuruecksetzens, Faktoren fuer Schaden und Heilung |

Ein Rang nennt `id`, `requires` (Rang davor), `name`, `text` mit Platzhaltern (`{stage.distance}`), `category`, `phase`
(`cast`, `travel`, `effect`, `aftermath`), `priority`, `compatibility` (`overlap`: `stack`, `sequence`, `replace`;
`needs`: was die Faehigkeit haben muss), `operations`, dazu `animation` und `visual`.

| Operation | Wirkung |
|---|---|
| `set`, `add`, `multiply` | aendert eine Zahl (`stat`), zum Beispiel `distance`, `radius`, `zone.life` |
| `enable` | Schalter: `any_direction`, `through_bodies`, `evasive`, `pierce`, `zone_follows` |
| `reshape` | ersetzt die Art der Grundbewegung |
| `stage` | haengt eine weitere Bewegung an, `recast` macht sie erneut ausloesbar |
| `trigger` | bei `on` (z. B. `impact`, `hit`, `kill`, `travel`, `zone_end`) geschieht `effect` (z. B. `burst`, `volley`, `chain`, `zone`, `echo`) |

Der Lader ist streng: unbekannte Schluessel, doppelte ids, fehlende Vorgaenger oder Raenge ohne Wirkung werden mit Pfad
gemeldet und die Datei abgelehnt. Eine neue Richtung braucht nur JSON. Eine neue Grundfaehigkeit braucht zusaetzlich einen
Eintrag in `AbilityId` (Netz, Haltung und Symbol haengen daran).

## Ablauf

1. `AbilityLibrary` liest die Dateien, `EvolutionProgress` haelt die Raenge des Helden.
2. `AbilityComposer` sortiert die Modifikatoren (Prioritaet, Phase, id), wendet erst Struktur, dann Zahlen an und legt die
   Zeitleiste ohne Ueberschneidung hintereinander. `ModifierTrace` haelt fest, was jeder Rang getan hat.
3. Das Ergebnis ist eine `SkillDef` je Kombination, einmal berechnet (`composedAbility`).
4. `ability_run.cpp` fuehrt Bewegung und Marken aus, `ability_triggers.cpp` die Ausloeser. `depth` und `limit` begrenzen
   Ketten, sodass sich nichts endlos selbst ausloest.
5. Bild, Ton und Haltung lesen dieselbe Definition (`AbilityVisualController`, `AnimationEventController`).

Der Server entscheidet: ein Client schickt nur `EvolutionRequest` (Faehigkeit, Richtung, Rang). `SkillPointManager` prueft
Punkte und Voraussetzung. Der Schnappschuss traegt die Raenge der anderen Figuren und eine Pruefsumme der Regeln.
Gespeichert werden die Raenge im Spielstand; was nicht mehr erlaubt ist, wird beim Laden zurueckgegeben.

## Werkzeuge

- `mm_abilities` (Ziel im Build): `mm_abilities aether_pulse 2/1/3 --probe` zeigt Reihenfolge, Zeitplan, Weg und Ausloeser,
  `--alle` die Tabelle aller 64 Kombinationen, `--pruefen` prueft die Dateien.
- `mmairpg --faehigkeiten-debug`: Wege, Trefferflaechen, Zonen und Geschosse im Spiel.
- `mmairpg --ui entwicklung,1 --entwicklung 2/1/3`: Werkstatt mit geplanter Kombination;
  `--studio --bildfolge --entwicklung 2/1/3` zeigt die Phasen.
- `mm_tests Entwicklung`: alle 1280 Kombinationen (Wirkung jedes Rangs, Zeitplan, Kollision, Grenzen, Bilder), Punkte,
  Speichern, Server und Client.
