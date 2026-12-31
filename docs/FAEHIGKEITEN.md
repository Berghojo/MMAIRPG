# Entwicklung der Faehigkeiten

Jede der 25 Klassenfaehigkeiten hat **drei eigenstaendige Pfade** zu je 27 Knoten: drei Speichen zu je neun Ringen.
Klassen mit **Elementpfaden** (inzwischen alle) haben sechs: die ersten drei bleiben, dahinter kommen drei Elemente, jedes mit einer eigenen Spielweise.
Eine Datei nennt entweder drei oder sechs `directions` (`AbilityDefinition::paths`), `web` und `stats` haben je Pfad drei Zeilen; das Element legt `elementalPath` (element_effects.cpp) fest.
Kein Knoten verbindet zwei Pfade und keiner setzt einen anderen Pfad voraus. **Ein Held geht immer nur einen Pfad**, und zwar mit allen fuenf Faehigkeiten: nur dessen Knoten wirken, er bestimmt auch Grundangriff, Ausweichen und Flug
(`EvolutionProgress::paths`, Wunsch `ChoosePath`). Was auf den anderen Pfaden gebaut ist, bleibt gespeichert; jeder Pfad hat sein eigenes Punktebudget. Gewechselt wird frei, aber nicht im Kampf (4 s Ruhe).
Der erste Knoten ohne gewaehlten Pfad waehlt ihn. Alte Spielstaende gehen den Pfad mit den meisten Knoten. Keine Kombination steht als eigene Faehigkeit im Code, jede wird aus der Grundfaehigkeit
und den gewaehlten Knoten zusammengesetzt.

- Auf der mittleren Speiche jedes Pfads liegen Rang I, II und III (Ring 1, 4, 7).
- 18 kleine Knoten (`facets`) sind **Verstaerker**: jeder macht staerker, was die Raenge desselben Pfads tun, und bringt dazu einen kleinen Wert.
- 6 kleine Knoten sind **Effekt-Knoten** (`isEffectNode`, im Netz Rauten): Ring 4 der aeusseren Speichen, Ring 5 der mittleren und der ganze aeusserste Ring (von 0 gezaehlt). Jeder hat eine eigene Wirkung, die zur Spielweise des Pfads passt.
- Jeder Knoten, ob klein oder gross, gibt dem ganzen Helden ausserdem dauerhaft einen **Heldenwert** (`stats`).

## Ebenen mit drei Moeglichkeiten

Ein Pfad mit `ways` statt `ranks` ist in neun **Ebenen** gebaut (`EvolutionDefinition::tiered`); bisher ist das der Windpfad des Ronin, die uebrigen
Pfade sind noch Netze. Jede Ebene bietet drei Moeglichkeiten, eine je Richtung, und genau eine davon laesst sich nehmen. Die naechste Ebene
oeffnet sich, egal welche es war: Die Richtungen lassen sich also Ebene fuer Ebene mischen. Ausserhalb des Kampfs tauscht ein Klick die Wahl
kostenlos aus, die Ebenen darueber bleiben (`AbilityDefinition::choose`, `swaps`).

- Ebene 1, 5 und 9 (I, II, III) sind **Schluesselwahlen**: Sie aendern Bewegung, Ziel, Ablauf oder Form der Faehigkeit. Kosten: 2, 4 und 6 Punkte.
- Ebene 3 und 7 (Rauten) antworten auf etwas, was im Kampf passiert.
- Ebene 2, 4, 6 und 8 machen die Faehigkeit selbst staerker, auch ohne einen anderen Knoten. Alle kleinen Ebenen kosten 2 Punkte.
- `core` ist die Regel des Pfads fuer diese Faehigkeit. Sie wirkt, sobald auf dem Pfad irgendetwas gewaehlt ist.
- Alle fuenf Faehigkeiten ganz ausgebaut kosten 120 Punkte, auf Stufe 60 hat man 126.

Der Windpfad des Ronin:

- **Sturmreiter**: Du selbst bist der Wind: weite Saetze, mitten durch die Gegner, und nie lange an einem Ort.
- **Wirbelrufer**: Du laesst Wirbel stehen, die Gegner festhalten. Triffst du einen Wirbel mit einem Hieb, fliegt er in deine Blickrichtung davon.
- **Klingentaenzer**: Deine Klingen fliegen allein weiter, kehren zu dir zurueck oder schwaermen in alle Richtungen aus.

| Faehigkeit | Ebene | Sturmreiter | Wirbelrufer | Klingentaenzer |
|---|---|---|---|---|
| Sichelschlag | I | Klingenritt | Stehender Wirbel | Heimkehr |
|  | II | Kehrtwind | Wirbelsaat | Dreiklang |
|  | III | Endloser Sturm | Auge des Sturms | Klingensturm |
| Susanoo | I | Im Schlepptau | Sturmmantel | Tanzende Klingen |
|  | II | Ewiger Wind | Geteilter Sturm | Windschnitte |
|  | III | Sturmgestalt | Der Geist geht um | Letzter Tanz |
| Eisenruhe | I | Im Wind stehen | Sog der Ruhe | Gezogene Klinge |
|  | II | Rueckenwind | Wirbel der Parade | Klingenkranz |
|  | III | Zweiter Atem | Auge des Sturms | Tausend Schnitte |
| Wolkenpfad | I | Im Wind reiten | Sogspur | Klinge voraus |
|  | II | Windgleiter | Mitreissen | Doppelschnitt |
|  | III | Orkan | Windhose | Klingenweg |
| Himmelsiegel | I | Sturmflug | Sog der Hoehe | Heimkehrende Klingen |
|  | II | Boeensturm | Zwei Wetter | Klingenregen |
|  | III | Nie am Boden | Himmelsauge | Tausend Klingen |

Eigene Bausteine: `returns` laesst fliegende Klingen am Ende umkehren (sie folgen dem Helden, Ereignis `caught`), `batted` laesst einen Wirbel
davonfliegen, wenn ihn ein Hieb trifft, `crawl` laesst ihn Gegner jagen, `gustKeep` behaelt einen Teil der entladenen Boeen.
Kurzschreibweise fuer Werkzeuge und Bilder: `--entwicklung 4:123123123` = Pfad 4 und je Ebene die gewaehlte Richtung (0 = nichts).

## Heldenwerte

Alle Netze teilen sich dieselben acht Werte, dieselben, die links in der Leiste stehen (`boosts` in `balance.json`):

| Richtung | Werte je Knoten (aussen) |
|---|---|
| erste (Bewegung) | Tempo 0,2 % (0,6), Abklingen 0,3 % (0,9) |
| zweite (Angriff) | Angriff 0,5 % (1,5), Krit-Chance 0,3 % (0,9), Krit-Schaden 1 % (3) |
| dritte (Halt) | Ruestung 1 (3), Heilung/s 0,05 (0,15), Heilkraft 0,5 % (1,5; nur Bollwerk und Feldscher) |

Raenge geben ein Vielfaches davon (`rankBoost`): Rang I dreifach, II fuenffach, III achtfach. Sie aendern ausserdem die
Faehigkeit selbst; ihre Zahlen und Bilder folgen den vier Animationskatalogen.

## Wege

Ein Knoten ist offen, sobald ein Nachbar desselben Pfads gekauft ist: davor oder dahinter auf der Speiche, links oder rechts
auf dem Ring. In einen anderen Pfad fuehrt nur dessen eigener Einstieg.

| Knoten | Bedingung zusaetzlich zum Nachbarn | Kosten |
|---|---|---|
| Einstieg (Ring 0 der Rang-Speiche) | keine, haengt an der Faehigkeit selbst | 1 |
| Verbesserung | keine | 1, auf dem aeussersten Ring 2 |
| Rang I | keine | 2 |
| Rang II | Rang I, wenn der Rang `bound` ist | 3 |
| Rang III | Rang II desselben Pfads | 4 |

Ein Klick auf einen entfernten Knoten plant den billigsten Weg dorthin. Ein Zuruecknehmen im Plan nimmt alles mit, was
danach keinen Weg mehr hat. Punkte: 8 zu Beginn und 2 je Stufe, also 126 auf Stufe 60; das reicht fuer gut zwei Drittel eines Pfads ueber alle fuenf Faehigkeiten.

## Meisterschaft

Je mehr Knoten eine Faehigkeit hat, desto deutlicher praegt sie das Bild und die Haltung ihrer Klasse (`masteryTier`,
`NODES_FOR_TIER`), ohne die Figur zu ueberdecken. Jede Stufe behaelt, was die davor hatte:

| Stufe | ab Knoten | Klassengerechte Zeichen |
|---|---|---|
| 1 | 6 | dezenter Bodenkreis, Mondsiegel mit Mondphasen (Ronin) oder Schattenschleier (Klinge) |
| 2 | 14 | klasseneigener Akzent (Messingring, Heilkreuze, Klingenblitze, Visierring oder Mondbogen) |
| 3 | 27 (ein voller Pfad) | Dampf, Lichtband, Schattenfunken oder Windfaeden; zusaetzlicher Hoehepunkt-Ausbruch am Haupttreffer |
| 4 | 50 | gekroenter Klassenabschluss (zweiter Rand, Zwillingsklingen, Heilkrone oder Doppelmond); volle Drehung nur fuer Klingen-Wirbel |

Mit jeder Stufe gewinnt die klasseneigene Haltung an Nachdruck (tiefere Deckung beim Bollwerk, erhobener Laternenstab beim
Feldscher, schaerferer Schnitt bei Klinge und Ronin, ruhigerer Anschlag beim Schuetzen).

### Klassenthemen und Mischung

Jede Klasse hat eine eigene Grundidentitaet und drei Entwicklungs-Themen (Richtung 1, 2 und 3), die das Grundbild jeder
Faehigkeit in drei getrennten Raumzonen erweitern (Spur/Bewegung, Wirkung/Kante, Stand/Anker). Mehrere gewaehlte Pfade
stehen nebeneinander, ohne das Bild zu ueberladen (`EvolutionLook::theme`, `themeSummary`):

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
| `assets/abilities/<klasse>.json` | Grundfaehigkeit (Bewegung, Zeiten, Marken, Werte), ihre Richtungen (Pfade), `facets`, `web` und `stats` |
| `assets/abilities/balance.json` | Startpunkte, Punkte je Stufe, Kosten je Rang und je Verbesserung, Preis des Zuruecksetzens, Faktoren fuer Schaden und Heilung |

Ein Rang nennt `id`, `requires` (Rang davor), `name`, `text` mit Platzhaltern (`{stage.distance}`), `category`, `phase`
(`cast`, `travel`, `effect`, `aftermath`), `priority`, `compatibility` (`overlap`: `stack`, `sequence`, `replace`;
`needs`: was die Faehigkeit haben muss), `operations`, dazu `animation` und `visual`.

`facets` sind kleine benannte Verbesserungen (`id`, `name`, `text`, `add`: Werte je `stat`, dazu `operations` wie bei einem Rang). `special: true` macht daraus einen Effekt-Knoten: nur er darf Ausloeser haben, und er steht genau auf den sechs Plaetzen oben (der Lader prueft das). `boosts` in `balance.json` nennt je
Heldenwert `id`, `small` und `large`. `web` (Verbesserung) und `stats` (Heldenwert) haben je neun Zeilen
(Speichen, drei je Pfad, die mittlere mit den Raengen) zu je neun Eintraegen von innen nach aussen: die id, in `web` steht `*` fuer einen Rang. Jeder
Knoten muss die Faehigkeit auch im vollen Netz noch aendern (Test).

| Operation | Wirkung |
|---|---|
| `set`, `add`, `multiply` | aendert eine Zahl (`stat`), zum Beispiel `distance`, `radius`, `zone.life` |
| `enable` | Schalter: `any_direction`, `through_bodies`, `evasive`, `pierce`, `zone_follows`, `full_circle` (Rundumhieb statt fliegender Klinge) |
| `reshape` | ersetzt die Art der Grundbewegung |
| `stage` | haengt eine weitere Bewegung an, `recast` macht sie erneut ausloesbar |
| `trigger` | bei `on` (z. B. `impact`, `hit`, `kill`, `travel`, `zone_end`) geschieht `effect` (z. B. `burst`, `volley`, `chain`, `zone`, `echo`) |
| `tune` | verstaerkt eine Zahl (`field`) aller Ausloeser desselben Pfads mit dieser Wirkung (`effect`, wahlweise nur bei `on`) um den Anteil `by`; mehrere zaehlen zusammen. Steht dafuer kein Rang im Netz, geschieht nichts |

Wirkung `spend` verbraucht alles Gesammelte auf einmal (`resource`: `pressure`, `petals`, `gusts`, `thorns`); `damage`, `heal`, `amount` (Schild) und `seconds` (kuerzere Abklingzeit) zaehlen je Punkt.
Wert `pressureCuts`: so viele Druckpunkte werden waehrend der Faehigkeit zu weiteren Hieben.
Eigene Regeln der Effekt-Knoten (`path_traits.cpp`): `threadSlow`, `threadHaste` (nah am Eisfaden), `flanking` (Gegner zwischen Held und Schatten), `toxinPush`, `toxinScare`, `quakeSlow`, `preyHaste`, `polarRest`, `polarStunned`, `currentSlow`,
`thornGuard`, `mushroomGrowth`, `sporeSlow`, `gustDodge`, `gustOnDodge`.

Besondere Zahlen: `charges` (Aufladungen, jede kommt einzeln nach einer Abklingzeit zurueck), `tempo` (schnellerer Ablauf, 1 = normal), `travelTime` (Sekunden, die der Weg laenger dauert, damit man einen weiten Weg mit `turnRate` lenken kann), `prelude` (zwei Teile: Sekunden,
die der zweite Druck warten darf; der erste loest `on: prelude` am Ziel aus), `surge` (hoechstens so viele weitere Hiebe, einer je zwei getroffene Gegner), `markTime` (Dampfmal).
Hitze: Ausloeser `flight` (entlang der fliegenden Klinge), `armor_end`, `overheated`; Wirkungen `ignite` (`burn`, `burnTime`), `consume` (`seconds` kuerzere Abklingzeit), `overheat` (`damage`, `seconds`);
Ein `burst` mit `amount` gibt diesen Anteil des Schadens zurueck, den die eigene Abwehr seit der letzten Antwort geblockt hat (sinnvoll bei `on: warded`).
Zonen `fire` und `rift` mit `growth`/`growSeconds` (Wachstum), `fuse` (Zuendzeit), `fuel` (Schaden je Brennendem). Den Klang waehlt `evolvedSound` nach der Wirkung.
Zone `mine`: nach `fuse` scharf, geht unter dem ersten Gegner hoch, `maxAlive` zugleich. Zone `airstrike`: ab `fuse` alle `tick` s eine Bombe, `spacing` m auseinander; `atTarget` legt sie auf das Ziel, sonst `ahead` m voraus. Bewegung `grapple`: Haken zum Ziel, zur ersten Wand oder auf das Dach darueber. Wert `falloff`: Anteil des Schadens am Rand der Reichweite. `charge.pierce`: Gegner, die ein voll geladener Schuss durchschlaegt.
Elementpfade (`element_sim.cpp`), fuer alle Klassen nutzbar:
Wind: Wert `gale` (Anteil mehr Schaden je Boee). Wer ihn besitzt, sammelt alle 5 m eine Boee (hoechstens 5), im Stehen verfliegen sie; die naechste Faehigkeit mit `gale` verbraucht alle. Ausloeser `gale` (mit `full` nur bei 5 Boeen), Wirkung `gust` (`count`).
Schatten: Wirkung `sever` (`damage`, `radius`; ohne Umkreis nur der Getroffene) legt verborgene Schnitte. Sie oeffnen sich alle zusammen, wenn ihr Held 0,9 s lang nicht angreift, spaetestens nach 8 s, und werden je weiterem Schnitt 8 % staerker. Ausloeser `severed` (darf kein `sever` ausloesen).
Natur: Wirkung `petal` (`count`, hoechstens 8 Blueten): jede schwaecht einen Treffer um 35 % ab, Ausloeser `petal_lost`. Wirkung `scatter` (`damage`, `seconds`) schickt alle Blueten auf Gegner.
Elementpfade des Schuetzen (`marksman_elements.cpp`):
Wind: Wert `prey` (Anteil mehr Schaden je Stufe). Der zuletzt gejagte Gegner ist die Beute, jeder weitere Treffer auf sie bringt eine Stufe (hoechstens 10, hoechstens eine je 0,15 s). Wer 3 s lang nur andere trifft oder die Beute 6 s nicht trifft, verliert die Stufen; stirbt sie, geht die Haelfte auf den naechsten ueber. Bei 10 Stufen Ausloeser `prey_full`, danach 5 Stufen. Wirkung `prey` (`count` Stufen).
Gift: Wirkung `toxin` (`damage` je Meter Weg, `amount` je Sekunde, `seconds`; `radius` = alle im Umkreis). Je Sekunde zaehlen hoechstens 8 m, ein Sprung zaehlt 3 m, bis zu drei Dosen. Ausloeser `toxin_spent` nach je 12 m.
Erde: Ein erschuetterter Koerper behaelt seinen ersten Platz, bis er berstet oder die Zeit ablaeuft. Wirkung `shake` (`seconds`, `damage`, `radius` des Berstens; `amount` = erschuettert alle in diesem Umkreis, sonst nur den Getroffenen). Der erste Treffer eines anderen Faehigkeitsplatzes laesst den Koerper bersten (Ausloeser `quaked`); jedes weitere Bersten derselben Aktivierung ist 15 % staerker, bis zu fuenfmal.
Elementpfade der Klinge (`blade_elements.cpp`):
Schattenklinge: Wirkung `shade` (`seconds`, `amount` = Anteil des Schadens, `radius`) laesst den Schatten stehen, einer je Held, ein neuer ersetzt den alten. Jeder Grundangriff, der trifft, und jeder Hieb einer Faehigkeit wird 0,4 s spaeter
vom Schatten aus nachgeschlagen. Ausloeser `shade_struck` (darf weder `shade` noch `strike` ausloesen); der Schatten selbst gibt keine Kerben und kein Gift.
Eisklinge: Wirkung `thread` (`damage`, `seconds`) setzt einen Anker (hoechstens 5). Aufeinander folgende Anker bis 14 m Abstand verbindet ein Faden. Wer ihn kreuzt, nimmt Schaden und einen Punkt Frost, hoechstens einmal je Sekunde und Faden;
Geschleuderte, Gezogene und Stuermende doppelt, Bosse auch im Stehen. Wirkung `tighten` (`damage`) trifft alle bis 1,5 m an einem Faden und zerreisst das Netz. Ausloeser `thread_cut` (darf weder `thread` noch `tighten` ausloesen).
Feuerklinge: Wirkung `kindle` (`damage` je s, `seconds`, `amount`, mit `radius` auf alle) setzt in Brand; das Feuer wird mit fehlendem Leben bis um `amount` staerker. Unter 30 % Leben ist ein Brennender reif und glueht.
Faellt er durch einen Hieb (nicht durch das Feuer allein), kommt der Ausloeser `burnt_out`.

Elementpfade des Bollwerks (`bulwark_elements.cpp`), ebenfalls fuer alle Klassen nutzbar:
Blitz: Wirkung `polarize` (`damage`, `radius`, `seconds`, `count`) laedt den Betroffenen auf, ohne Betroffenen die bis zu `count` naechsten Gegner im Umkreis. Zwei vom selben Helden Geladene in `radius` Abstand werden zusammengezogen und krachen einmal zusammen (`damage` fuer beide, kurz betaeubt, beide Ladungen weg). Feste Gegner (Bosse, Titanen) bleiben stehen; ein allein geladener entlaedt sich, wenn die Ladung endet. Ausloeser `clashed` (darf nicht wieder laden).
Wasser: Wirkung `current` (`radius`, `seconds`, `amount` = Anteil bis 0,5) verbindet bis zu 6 Gegner. Ein Anteil jedes direkten Treffers auf einen trifft die anderen und wandert nicht weiter; von allem, was im selben Augenblick trifft, nur der haerteste. Ein neuer `current` nimmt weitere auf, verlaengert aber nicht. Am Ende Ausloeser `undertow` am Verbundenen, der dem Helden am naechsten steht, mit 40 bis 100 % Kraft, je nachdem wie viel der Strom getragen hat (voll bei 150 Schaden).
Natur: Wert `thorn` (Schaden je Dorne), Wirkung `thorns` (`count`, hoechstens 10 Dornen, 20 s). Jeder direkte Treffer gegen den Helden verbraucht eine und verletzt den Angreifer, Ausloeser `thorn_struck` (darf keine neuen Dornen geben). Mit erhobenem Schild waechst alle 0,4 s eine weitere. Wirkung `bristle` (`damage` je Dorne, `radius`) schiesst alle auf einmal ab.
Feldscher (`remedy_elements.cpp`), Pfade 4 bis 6:
Wasser: Wirkung `tide` (`radius`, `amount` = Anteil, `damage`): Verbuendete bekommen zurueck, was sie in den letzten 4 s verloren haben (`fx.ebb`, verrinnt gleichmaessig; gemerkt wird nur, solange ein Held mit dieser Wirkung in der Naehe der Gruppe ist).
Gegner im Umkreis erleiden `damage` und zusaetzlich die Haelfte des Zurueckgeflossenen (hoechstens 80). Die Erinnerung ist danach leer. Ab 45 Leben in einer Flut feuert `flooded` (darf keine `tide` ausloesen). Die Lebensleiste zeigt blau, was zurueckkommen kann.
Natur: Wirkung `spore` (`damage` je s, `seconds`, `count` = Spruenge, `radius`, `zone` vom Typ `mushroom`): sitzt auf einem Gegner und springt, wenn er stirbt oder von einer Faehigkeit desselben Feldschers getroffen wird (fruehestens nach 0,8 s).
Ohne Sprung oder ohne freien Gegner sprosst ein Heilpilz: der erste Verbuendete mit mindestens 10 % fehlendem Leben, der hineinlaeuft, isst ihn (`heal`); verwelkt er ungegessen, heilt er 30 % davon im Umkreis von 5 m. Hoechstens 6 je Held. Ausloeser `sprouted`, `mushroom_eaten` (duerfen kein `spore` ausloesen).
Wind: Wert `breeze` (Staerke). Drei verschiedene Faehigkeiten mit `breeze`, jede hoechstens 8 s nach der vorigen, loesen an der dritten `zephyr` aus; Schaden und Heilung zaehlen mit (Summe der Staerken)/3. Eine Wiederholung beginnt die Kette neu bei dieser Faehigkeit. Drei Punkte neben der Leiste zeigen die Kette.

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

## Grundangriff je Pfad

Der Pfad mit den meisten Knoten bestimmt, wie der Held normal zuschlaegt (`attackFormOf`, `classes.cpp`); ohne Knoten bleibt die schlichte
Form. Alle Formen stehen in `assets/abilities/attacks.json`: je Schritt die Koerperfigur (`move`, `game/sim/attack_moves.*`), Zeiten, Schaden, Reichweite,
Vorstoss (`advance`) und `triggers` wie bei einer Faehigkeit (Slot `BASIC_SLOT`). Beim Schuetzen ist Schritt 1 der Schuss, Schritt 2 das Ablassen,
Schritt 3 der letzte Schuss davor. Der Test "keine Form schlaegt viel haerter oder schwaecher zu" haelt den Schaden zwischen 75 % und 145 % der schlichten Form.
Ansehen: `mm_charview --archetype <0|1|2|3|8> --lod 1 --angriff 35 --out <ordner>` (ein Bild je Form, eine Zeile je Schlag).

| Klasse | Pfad | Form | |
|---|---|---|---|
| Bollwerk | `flow` | Bebenschlag | Zwei Hiebe, dann kracht der Schild in den Boden und laesst ihn beben. |
| Bollwerk | `ember` | Ambosshiebe | Schwere Hiebe wie am Amboss. Der Spalter setzt alles in Brand. |
| Bollwerk | `oath` | Lichtwacht | Hieb, Rueckhand und ein Schildstoss, der dich und deine Gruppe mit Licht schuetzt. |
| Bollwerk | `lightning` | Funkenschlag | Schneller als jeder andere Schildkampf. Der Schildhaken laedt einen Gegner auf. |
| Bollwerk | `water` | Wellengang | Weite, wiegende Hiebe. Der Drehhieb verbindet die Gegner um dich mit einem Strom. |
| Bollwerk | `thorns` | Rankenhiebe | Du bleibst in Deckung und schlaegst tief. Der Schildstoss laesst dir eine Dorne wachsen. |
| Feldscher | `blood` | Aderschnitt | Der Stab schlaegt wie eine Sense. Der letzte Schnitt saugt Leben ab und gibt es dem am schwersten Verletzten. |
| Feldscher | `holy` | Lichtsegen | Zwei Schwuenge, dann hebst du die Laterne: Licht heilt deine Gruppe und blendet die Gegner. |
| Feldscher | `tech` | Kurzschluss | Praezise Stoesse. Der dritte entlaedt sich auf zwei weitere Gegner. |
| Feldscher | `water` | Wellenschlag | Weite Kreise mit dem Stab. Der letzte holt ein wenig des eben verlorenen Lebens zurueck. |
| Feldscher | `nature` | Saatstoss | Du stoesst den Stab in die Erde. Beim dritten Schlag befaellt eine Spore den Gegner. |
| Feldscher | `wind` | Windreigen | Leicht und immer in Bewegung. Nach dem Kreisel lauft ihr alle schneller. |
| Klinge | `storm` | Blitzklingen | Fuenfmal so schnell gedacht wie geschlagen: vier Stiche im Vorstossen, der letzte springt als Blitz weiter. |
| Klinge | `venom` | Schlangenbiss | Niedrige, schleichende Schnitte. Jeder zweite Treffer vergiftet. |
| Klinge | `steam` | Kolbenfaeuste | Kurze, harte Schlaege. Der Kreuzhieb baut Druck auf und stoesst zurueck. |
| Klinge | `shadow` | Doppelgaenger | Du schlaegst weit und verschwindest halb darin. Nach dem Kreisel steht kurz dein Schatten neben dir. |
| Klinge | `ice` | Fadenzieher | Weite Scherenschnitte. Jeder Abschluss setzt einen Anker, zwischen zweien spannt sich ein Eisfaden. |
| Klinge | `fire` | Henkerstanz | Drehende, brennende Klingen. Je weniger Leben der Gegner hat, desto heisser brennt er. |
| Schuetze | `electricity` | Spulenfeuer | Schnelles Feuer. Der letzte Schuss vor dem Abkuehlen springt als Blitz auf drei weitere Gegner. |
| Schuetze | `powder` | Schrotsalve | Drei Kugeln auf kurze Entfernung. Der letzte Schuss ist eine Sprengladung. |
| Schuetze | `technology` | Zielrechner | Ruhige, praezise Schuesse mit grosser Reichweite. Sie suchen ihr Ziel, der letzte durchschlaegt alles. |
| Schuetze | `wind` | Jagdlauf | Schuesse aus der Drehung. Der letzte bringt dir eine Stufe auf deine Beute. |
| Schuetze | `poison` | Giftpfeile | Leise Schuesse. Jeder letzte vergiftet, und der Vergiftete leidet unter jedem Schritt. |
| Schuetze | `earth` | Gesteinsbrecher | Schwere Kugeln mit Wucht. Der letzte Schuss erschuettert sein Ziel. |
| Ronin | `flow` | Kolbenschlag | Drei schwere Hiebe. Der dritte entlaedt Dampf und schleudert alle vor dir zurueck. |
| Ronin | `ember` | Schmiedehiebe | Langsam und wuchtig. Jeder Hieb setzt in Brand, der Sprunghieb laesst den Boden brennen. |
| Ronin | `oath` | Eissiegel | Schwertziehen aus der Ruhe: weite, stille Schnitte, die Frost bringen. Drei Frost frieren ein. |
| Ronin | `wind` | Sturmtanz | Vier schnelle Schnitte im Vorwaertslaufen. Der Drehhieb bringt dir eine Boee. |
| Ronin | `shade` | Schattenschritt | Tief geduckte Schnitte. Der letzte legt einen verborgenen Schnitt, der aufgeht, wenn du innehaeltst. |
| Ronin | `bloom` | Bluetenreigen | Runde, fliessende Drehungen, die alles um dich treffen. Der zweite Dreher laesst eine Bluete wachsen. |

## Ausweichen und Fliegen je Pfad

Derselbe Pfad, der den Grundangriff bestimmt (`CharacterState::attackForm`), bestimmt auch Ausweichen und Flug. Alles steht in `assets/abilities/movement.json`, gelesen in
`MoveForm` (`game/sim/move_forms.*`), abgefragt nur ueber `WorldSim::movesOf(actor)`:

- `dodge`: Figur (`move`: sprung, rutschen, drehung, rolle, satz, blitzschritt, stoss), `distance`, `burst` (so lange trifft nichts), `energy` und `triggers` wie beim Grundangriff:
  `effect` wirkt beim Losspringen, `strike` am Ende des Satzes (`raiseDodge`, `landDodge`).
- `flight`: Haltung (`move`: schub, gleiten, schweben, spirale, surfen, sturm), `speed`, `climb` (Steigkraft), `drain` (Dampfverbrauch), `turn` (Wendigkeit).

Die Haltungen stehen in `game/sim/move_poses.*`, die Spur in der Farbe des Pfads in `game/content/movement_trail.*`. Ansehen: `mm_charview --archetype <0|1|2|3|8> --lod 1 --bewegungen 60 --out <ordner>`,
im Spiel `--simulate flight --class <klasse> --entwicklung 0/0/0/3/0/0`. Tests: "Bewegung der Pfade".

| Klasse | Pfad | Ausweichen | Flug |
|---|---|---|---|
| Ronin | `flow` | Kolbenstoss: Du rammst dich mit Dampfdruck vorwaerts und wirfst Gegner am Ziel zurueck. | Druckstrahl: Ein harter Strahl: du steigst schnell, verbrauchst aber mehr Dampf. |
| Ronin | `ember` | Glutrolle: Du rollst durch die Glut. Wo du losrollst, brennt der Boden. | Feuersturm: Du schiesst wie ein Feuerball geradeaus und lenkst schwerer. |
| Ronin | `oath` | Stiller Schritt: Du gleitest auf Eis davon und laesst einen Schild aus Frost auf dir zurueck. | Frostgleiten: Ruhig und weit: du verbrauchst wenig Dampf. |
| Ronin | `wind` | Windsatz: Ein weiter Satz mit dem Wind. Er bringt dir eine Boee. | Falkenflug: Der schnellste Flug, wendig wie ein Falke. |
| Ronin | `shade` | Schattenschritt: Du bist sofort woanders und laeufst kurz schneller. | Schattenflug: Flach und lautlos wie ein Schatten. |
| Ronin | `bloom` | Bluetendrehung: Du drehst dich aus dem Weg und laesst eine Bluete wachsen. | Bluetentanz: Du laesst dich in weiten Kreisen tragen. |
| Klinge | `storm` | Blitzschritt: Ein Blitz, und du bist da. Der Donner trifft alle am Ziel. | Blitzflug: Schnell und geradeaus, eine Faust voraus. |
| Klinge | `venom` | Schlangenrutsch: Du rutschst tief weg und hinterlaesst Giftnebel. | Giftschwinge: Tief geduckt durch die Luft, sparsam im Dampf. |
| Klinge | `steam` | Kesselstoss: Du laesst Druck ab, stoesst dich davon und wirfst Gegner zurueck. | Ueberdruck: Volle Kraft nach oben, mit hohem Verbrauch. |
| Klinge | `shadow` | Schattentausch: Du verschwindest. An deiner Stelle bleibt kurz dein Schatten. | Schattenflug: Flach und lautlos wie ein Schatten. |
| Klinge | `ice` | Eisbahn: Du gleitest ueber Eis und setzt einen Anker fuer deine Faeden. | Eisgleiter: Du stehst seitlich in der Luft wie auf einem Brett aus Eis. |
| Klinge | `fire` | Flammendrehung: Du wirbelst davon und laesst Flammen zurueck. | Feuerkreisel: Du schraubst dich brennend durch die Luft. |
| Schuetze | `electricity` | Kurzer Funke: Du springst als Funke weiter. Am Ziel knistert es. | Magnetschweben: Du schwebst aufrecht und hast die Haende frei zum Zielen. |
| Schuetze | `powder` | Sprengsatz: Eine kleine Ladung schleudert dich weg und trifft alle neben dir. | Raketenritt: Eine Rakete mit dir vorne dran. Lenken ist Gluecksache. |
| Schuetze | `technology` | Dueseneinsatz: Kleine Duesen bringen dich zur Seite, ein Schild faengt den Rest ab. | Ruhige Lage: Der Rechner haelt dich ruhig in der Luft und spart Dampf. |
| Schuetze | `wind` | Haken schlagen: Du drehst dich im Laufen weg und wirst danach schneller. | Seglerflug: Weit und schnell mit dem Wind. |
| Schuetze | `poison` | Giftwolke: Du tauchst weg und laesst eine Giftwolke stehen. | Lauerflug: Leise und sparsam, immer auf der Lauer. |
| Schuetze | `earth` | Schwere Rolle: Du rollst ab, und der Boden bebt unter dir. | Schwerer Schub: Schwer, aber kraftvoll nach oben. |
| Bollwerk | `flow` | Bebenramme: Du rammst mit dem Schild voran und laesst den Boden beben. | Schwerer Schub: Schwer, aber kraftvoll nach oben. |
| Bollwerk | `ember` | Kesselsprung: Du springst mit heissem Dampf weg, wo du standest brennt es. | Hochofen: Ein brennendes Geschoss aus Messing. |
| Bollwerk | `oath` | Lichtschritt: Du trittst zur Seite und schuetzt dich und deine Nachbarn mit Licht. | Himmelfahrt: Aufrecht und ruhig, vom Licht getragen. |
| Bollwerk | `lightning` | Blitzramme: Du schlaegst wie ein Blitz ein und triffst alle am Ziel. | Gewitterflug: Geradeaus durch die Wolken. |
| Bollwerk | `water` | Wellenritt: Eine Welle traegt dich davon und verbindet die Gegner mit einem Strom. | Wellenreiter: Du stehst auf deiner eigenen Welle. |
| Bollwerk | `thorns` | Dornenrolle: Du rollst dich ein, dabei waechst dir eine Dorne. | Samenflug: Du treibst wie ein Samen und brauchst kaum Dampf. |
| Feldscher | `blood` | Aderlass: Du gleitest an deinen Gegnern vorbei und nimmst ihnen etwas Leben. | Blutschwinge: Mit weiten Armen, schnell und tief. |
| Feldscher | `holy` | Lichtschritt: Ein Lichtblitz, und wer neben dir steht, wird geheilt. | Heiligenschein: Aufrecht und ruhig, vom Licht getragen. |
| Feldscher | `tech` | Notduese: Eine Duese reisst dich weg, eine Entladung haelt Gegner fern. | Schwebegurt: Der Gurt haelt dich in der Luft, du hast die Haende frei. |
| Feldscher | `water` | Rueckstroemung: Du laesst dich davontragen und holst etwas verlorenes Leben zurueck. | Wellenreiter: Du stehst auf deiner eigenen Welle. |
| Feldscher | `nature` | Sporensprung: Du springst weg, und wo du standest waechst ein Heilpilz. | Samenflug: Du treibst wie ein Samen und brauchst kaum Dampf. |
| Feldscher | `wind` | Leichter Schritt: Du drehst dich davon, und alle um dich werden schneller. | Vogelflug: Weit und leicht mit dem Wind. |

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
Aeltere Spielstaende mit `ranks` je Richtung werden weiter gelesen. Staende der Version 1 mit Bruecken und Krone werden umgerechnet (`nodeOfBridgedWeb`):
was noch erreichbar ist, bleibt, der Rest kommt als Punkte zurueck.

## Werkzeuge

- `mm_abilities` (Ziel im Build): `mm_abilities aether_pulse 2/1/3 --probe` (oder `voll`) zeigt Reihenfolge, Zeitplan, Weg und Ausloeser,
  `--alle` eine Tabelle der Rangkombinationen, `--pruefen` prueft die Dateien.
- `mmairpg --faehigkeiten-debug`: Wege, Trefferflaechen, Zonen und Geschosse im Spiel.
- `mmairpg --ui entwicklung,1[,<x>,<y>[,<zoom>]] --entwicklung 2/1/3`: Werkstatt mit geplanter Kombination, das Netz um x und y verschoben und vergroessert (1 bis 2,5);
  `--studio --bildfolge --entwicklung 2/1/3` zeigt die Phasen.
- `mm_tests Entwicklung`: jede erreichbare Kombination setzt sich gueltig zusammen; eine Auswahl wird gespielt (Wirkung
  jedes Knotens, Zeitplan, Kollision, Grenzen, Bilder). Dazu Wege, Punkte,
  Speichern, Server und Client.
