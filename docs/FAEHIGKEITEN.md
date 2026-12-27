# Entwicklung der Faehigkeiten

Jede der 25 Klassenfaehigkeiten hat ein Netz aus **109 Knoten**: zwoelf Speichen zu je neun Ringen und eine **Krone**.
Punkte lassen sich frei verteilen; keine Kombination steht als eigene Faehigkeit im Code, jede wird aus der Grundfaehigkeit
und den gewaehlten Knoten zusammengesetzt.

- Je Richtung vier Speichen. Auf der ersten liegen Rang I, II und III (Ring 1, 4, 7).
- Auf der dritten Speiche jeder Richtung liegt auf Ring 4 eine **Bruecke** zur naechsten Richtung.
- Alle uebrigen Knoten sind kleine Verbesserungen (`facets`); die aeussersten sind staerker.
- Jeder Knoten, ob klein oder gross, gibt dem ganzen Helden ausserdem dauerhaft einen **Heldenwert** (`stats`).

## Heldenwerte

Alle Netze teilen sich dieselben acht Werte, dieselben, die links in der Leiste stehen (`boosts` in `balance.json`):

| Richtung | Werte je Knoten (aussen) |
|---|---|
| erste (Bewegung) | Tempo 0,2 % (0,6), Abklingen 0,3 % (0,9) |
| zweite (Angriff) | Angriff 0,5 % (1,5), Krit-Chance 0,3 % (0,9), Krit-Schaden 1 % (3) |
| dritte (Halt) | Ruestung 1 (3), Heilung/s 0,05 (0,15), Heilkraft 0,5 % (1,5; nur Bollwerk und Feldscher) |

Raenge, Bruecken und Krone geben ein Vielfaches davon (`rankBoost`, `bridgeBoost`, `crownBoost`): Rang I dreifach, II fuenffach,
III achtfach, eine Bruecke fuenffach, die Krone sechsfach und gleich drei Werte (`crownStats`). Die Speichen der Bruecken mischen
beide Nachbarn. Raenge, Bruecken und Krone aendern weiter die Faehigkeit selbst; ihre Zahlen und Bilder folgen den vier
Animationskatalogen.

## Wege

Ein Knoten ist offen, sobald ein Nachbar gekauft ist: davor oder dahinter auf der Speiche, links oder rechts auf dem Ring
(der Ring ist geschlossen, auch ueber Richtungsgrenzen). Fuer fast jeden Knoten gibt es so viele Wege.

| Knoten | Bedingung zusaetzlich zum Nachbarn | Kosten |
|---|---|---|
| Einstieg (Ring 0 der Rang-Speiche) | keine, haengt an der Faehigkeit selbst | 1 |
| Verbesserung | keine | 1, auf dem aeussersten Ring 2 |
| Rang I | keine | 2 |
| Rang II | Rang I, wenn der Rang `bound` ist | 3 |
| Rang III | Rang II derselben Richtung | 4 |
| Bruecke | keine | 3 |
| Krone | zwei beliebige Bruecken (kein Nachbar noetig) | 5 |

Ein Klick auf einen entfernten Knoten plant den billigsten Weg dorthin. Ein Zuruecknehmen im Plan nimmt alles mit, was
danach keinen Weg mehr hat. Punkte: 8 zu Beginn und 4 je Stufe; ein volles Netz kostet rund 150.

## Meisterschaft

Je mehr Knoten eine Faehigkeit hat, desto deutlicher praegt sie das Bild und die Haltung ihrer Klasse (`masteryTier`,
`NODES_FOR_TIER`), ohne die Figur zu ueberdecken. Jede Stufe behaelt, was die davor hatte:

| Stufe | ab Knoten | Klassengerechte Zeichen |
|---|---|---|
| 1 | 6 | dezenter Bodenkreis, Mondsiegel mit Mondphasen (Ronin) oder Schattenschleier (Klinge) |
| 2 | 18 | klasseneigener Akzent (Messingring, Heilkreuze, Klingenblitze, Visierring oder Mondbogen) |
| 3 | 35 | Dampf, Lichtband, Schattenfunken oder Windfaeden; zusaetzlicher Hoehepunkt-Ausbruch am Haupttreffer |
| 4 | 60 | gekroenter Klassenabschluss (zweiter Rand, Zwillingsklingen, Heilkrone oder Doppelmond); volle Drehung nur fuer Klingen-Wirbel |

Mit jeder Stufe gewinnt die klasseneigene Haltung an Nachdruck (tiefere Deckung beim Bollwerk, erhobener Laternenstab beim
Feldscher, schaerferer Schnitt bei Klinge und Ronin, ruhigerer Anschlag beim Schuetzen).

### Klassenthemen und Mischung

Jede Klasse hat eine eigene Grundidentitaet und drei Entwicklungs-Themen (Richtung 1, 2 und 3), die das Grundbild jeder
Faehigkeit in drei getrennten Raumzonen erweitern (Spur/Bewegung, Wirkung/Kante, Stand/Anker). Mehrere gewaehlte Richtungen
und Bruecken mischen diese Themen ohne Ueberladung (`EvolutionLook::theme`, `EvolutionLook::bridges`, `themeSummary`):

| Klasse | Identitaet | Richtung 1 (Spur) | Richtung 2 (Wirkung) | Richtung 3 (Anker) |
|---|---|---|---|---|
| Bollwerk | Kesselritter | Seismisch (Staub, Risse im Boden) | Hitze (Glutfunken, Feuer) | Heilig (Lichtstrahlen, Siegel) |
| Feldscher | Feldarzt | Blutpfad (Blutstroeme, Lachen) | Lichtpfad (Lichtstrahlen, geweihter Boden) | Technikpfad (Lichtboegen, Naniten, Spulen, Drohnen) |
| Klinge | Gassenschlaechter | Blitzpfad (Nachbilder, Blitze) | Giftpfad (gruener Bogen, Giftwolken) | Dampfpfad (Dampfschwaden) |
| Schuetze | Aetherschuetze | Elektrizitaet (Soglinien) | Schwarzpulver (Funkenblitz) | Technologie (Visierring) |
| Ronin | Aethersamurai | Dampfpfad (Windfaeden, Dampfschwaden) | Hitzepfad (Glutbogen, Flammen) | Kaeltepfad (Mondsiegel, Eis) |

## Im Spiel

**K** oeffnet die Werkstatt: links das Netz (Klick plant einen Knoten oder nimmt ihn zurueck, **R** baut ein, **Q** verwirft,
**X** setzt zurueck, **1** bis **5** oder Tab waehlt die Faehigkeit), rechts oben ein leerer Vorfuehrraum mit einer Uebungspuppe und der echten
Faehigkeit, darunter Erklaerung, Bewegung und Wirkung (gruen = kaeme dazu). Ein Treffer schliesst das Fenster.
Farbige Punkte am Symbol zeigen eingebaute Raenge. Jede Klasse hat ihr eigenes Punktebudget.

## Dateien

| Datei | Inhalt |
|---|---|
| `assets/abilities/<klasse>.json` | Grundfaehigkeit (Bewegung, Zeiten, Marken, Werte), ihre Richtungen, `bridges` (Richtung 1-2, 2-3, 3-1), `crown`, `facets`, `web` und `stats` |
| `assets/abilities/balance.json` | Startpunkte, Punkte je Stufe, Kosten je Rang, je Bruecke, je Verbesserung und fuer die Krone, Preis des Zuruecksetzens, Faktoren fuer Schaden und Heilung |

Ein Rang nennt `id`, `requires` (Rang davor), `name`, `text` mit Platzhaltern (`{stage.distance}`), `category`, `phase`
(`cast`, `travel`, `effect`, `aftermath`), `priority`, `compatibility` (`overlap`: `stack`, `sequence`, `replace`;
`needs`: was die Faehigkeit haben muss), `operations`, dazu `animation` und `visual`.

`facets` sind kleine benannte Verbesserungen (`id`, `name`, `text`, `add`: Werte je `stat`), `boosts` in `balance.json` nennt je
Heldenwert `id`, `small` und `large`. `web` (Verbesserung) und `stats` (Heldenwert) haben je zwoelf Zeilen
(Speichen) zu je neun Eintraegen von innen nach aussen: die id, in `web` steht `*` fuer Rang und Bruecke. Jeder
Knoten muss die Faehigkeit auch im vollen Netz noch aendern (Test).

| Operation | Wirkung |
|---|---|
| `set`, `add`, `multiply` | aendert eine Zahl (`stat`), zum Beispiel `distance`, `radius`, `zone.life` |
| `enable` | Schalter: `any_direction`, `through_bodies`, `evasive`, `pierce`, `zone_follows`, `full_circle` (Rundumhieb statt fliegender Klinge) |
| `reshape` | ersetzt die Art der Grundbewegung |
| `stage` | haengt eine weitere Bewegung an, `recast` macht sie erneut ausloesbar |
| `trigger` | bei `on` (z. B. `impact`, `hit`, `kill`, `travel`, `zone_end`) geschieht `effect` (z. B. `burst`, `volley`, `chain`, `zone`, `echo`) |

Besondere Zahlen: `charges` (Aufladungen, jede kommt einzeln nach einer Abklingzeit zurueck), `tempo` (schnellerer Ablauf, 1 = normal), `prelude` (zwei Teile: Sekunden,
die der zweite Druck warten darf; der erste loest `on: prelude` am Ziel aus), `surge` (hoechstens so viele weitere Hiebe, einer je zwei getroffene Gegner), `markTime` (Dampfmal).
Hitze: Ausloeser `flight` (entlang der fliegenden Klinge), `armor_end`, `overheated`; Wirkungen `ignite` (`burn`, `burnTime`), `consume` (`seconds` kuerzere Abklingzeit), `overheat` (`damage`, `seconds`);
Zonen `fire` und `rift` mit `growth`/`growSeconds` (Wachstum), `fuse` (Zuendzeit), `fuel` (Schaden je Brennendem). Den Klang waehlt `evolvedSound` nach der Wirkung.
Zone `mine`: nach `fuse` scharf, geht unter dem ersten Gegner hoch, `maxAlive` zugleich. Zone `airstrike`: ab `fuse` alle `tick` s eine Bombe, `spacing` m auseinander; `atTarget` legt sie auf das Ziel, sonst `ahead` m voraus. Bewegung `grapple`: Haken zum Ziel, zur ersten Wand oder auf das Dach darueber. Wert `falloff`: Anteil des Schadens am Rand der Reichweite. `charge.pierce`: Gegner, die ein voll geladener Schuss durchschlaegt.
Klinge: Werte `notches` (Kerben je Treffer), `reap` (Schaden je Kerbe, die eine Marke `reap` erntet), `toxin` (staerkeres Gift), `huntRange` (Reichweite einer Marke `hunt`, die zum naechsten Gegner springt);
Ausloeser `ruptured`, `collapsed`, `poison_death`; Wirkungen `notch`, `venom` (`count`, `radius`), `erupt` (`damage` je Gift), `pressure` (`count`), `vent` (`damage` und `knockback` je Druck, erst ab `amount`),
`flash` (hinter den Gegner, hoechstens `radius` weit); Zone `miasma`, Feld `venom` an Zonen und an `burst`/`chain`.

Blut: `price` (Anteil des eigenen Lebens, nie unter 15 %), Zonen `blood` und jede Zone mit `drain`; Wirkungen `drain` (Schaden, der als Heilung zu den drei am schwersten Verletzten fliesst),
`harvest` (reisst Blutungen auf: der Rest kommt doppelt und sofort), `pact` (eigener Schaden heilt), `bond` (Gebundene teilen Treffer, daran stirbt niemand).
Licht: `overflow` (ueberzaehlige Heilung wird Schild), Wirkungen `grace` (ein toedlicher Treffer laesst Leben uebrig, danach `on: saved`), `dazzle` (weniger Schaden), Zonen `sanctum` (befreit von Verlangsamung und
Fluch) und `judgement` (Lichtstrahl nach `fuse`, `seeks` = sucht den naechsten Gegner im Umkreis).
Technik: Wirkungen `nanites` (heilen je Sekunde und springen vom Gesunden zum Verletzten), `overclock` (Abklingzeiten laufen schneller); Zonen `coil` (Blitzspule, zwischen zweien trifft der Bogen jeden), `medic` (Drohne,
die Verletzte sucht), `repels` (die Barriere haelt feindliche Geschosse auf). Alles davon steht in `game/sim/remedy_sim.cpp`.

Der Lader ist streng: unbekannte Schluessel, doppelte ids, fehlende Vorgaenger oder Raenge ohne Wirkung werden mit Pfad
gemeldet und die Datei abgelehnt. Eine neue Richtung braucht nur JSON. Eine neue Grundfaehigkeit braucht zusaetzlich einen
Eintrag in `AbilityId` (Netz, Haltung und Symbol haengen daran).

## Ablauf

1. `AbilityLibrary` liest die Dateien und kennt die Wege (`AbilityDefinition::opens`), `EvolutionProgress` haelt die Knoten des
   Helden als Bitmaske (`AbilityBuild`).
2. `AbilityComposer` sortiert die Modifikatoren (Prioritaet, Phase, id), wendet erst Struktur, dann Zahlen an und legt die
   Zeitleiste ohne Ueberschneidung hintereinander. `ModifierTrace` haelt fest, was jeder Rang getan hat.
3. Das Ergebnis ist eine `SkillDef` je Kombination, beim ersten Gebrauch berechnet und behalten (`composedAbility`).
4. `ability_run.cpp` fuehrt Bewegung und Marken aus, `ability_triggers.cpp` die Ausloeser. `depth` und `limit` begrenzen
   Ketten, sodass sich nichts endlos selbst ausloest.
5. Bild, Ton und Haltung lesen dieselbe Definition (`AbilityVisualController`, `AnimationEventController`).

Der Server entscheidet: ein Client schickt nur `EvolutionRequest` (Faehigkeit, Knoten). `SkillPointManager` prueft
Punkte und Weg. Der Schnappschuss traegt die Raenge der anderen Figuren und eine Pruefsumme der Regeln.
Gespeichert werden die Raenge im Spielstand; was nicht mehr erlaubt ist, wird beim Laden zurueckgegeben.
Aeltere Spielstaende mit `ranks` je Richtung werden weiter gelesen.

## Werkzeuge

- `mm_abilities` (Ziel im Build): `mm_abilities aether_pulse 2/1/3+12K --probe` (oder `voll`) zeigt Reihenfolge, Zeitplan, Weg und Ausloeser
  (`+12K` = Bruecken 1 und 2 und die Krone), `--alle` eine Tabelle der Rangkombinationen ohne und mit allen Bruecken, `--pruefen` prueft die Dateien.
- `mmairpg --faehigkeiten-debug`: Wege, Trefferflaechen, Zonen und Geschosse im Spiel.
- `mmairpg --ui entwicklung,1[,<x>,<y>[,<zoom>]] --entwicklung 2/1/3+1`: Werkstatt mit geplanter Kombination, das Netz um x und y verschoben und vergroessert (1 bis 2,5);
  `--studio --bildfolge --entwicklung 2/1/3` zeigt die Phasen.
- `mm_tests Entwicklung`: jede erreichbare Kombination setzt sich gueltig zusammen; eine Auswahl wird gespielt (Wirkung
  jedes Knotens, Zeitplan, Kollision, Grenzen, Bilder). Dazu Wege, Punkte,
  Speichern, Server und Client.
