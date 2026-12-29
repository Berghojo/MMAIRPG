# Gegnerfraktionen

Gegner bestehen aus drei Teilen: einer Definitionsdatei `assets/enemies/<fraktion>.json`, Modellen unter
`assets/models/enemies/<fraktion>/` und benannten Animationen. Werte, Faehigkeiten, Streifen, Beute und Auftraege aendern
sich allein durch die JSON-Datei; nach einem Neustart des Spiels gelten sie, ohne neu zu uebersetzen. Fehler in einer
Datei meldet das Spiel beim Start mit Fundstelle (`[Gegner] rustjack.json/enemies/lookout/...`), die betroffene Datei
wird nicht geladen.

**Gegner haben keine Stufe.** Jede Fraktion ist je Rang gleich stark (Leben, Schaden, Erfahrung, Beute), jede Karte ist von
Anfang an spielbar und hat ihre eigene Bedrohung:

| Karte | Heimatfraktion | dazu |
|---|---|---|
| Innenstadt | Schwarzdampf-Bund | Rostbuben |
| Aussenbezirk | Moorzirkel | Rostbuben, Korsaren |
| Industriebezirk | Aschenspul-Giesserei | Rostbuben |
| Hafenviertel | Himmelsmessing-Korsaren | Rostbuben, Schwarzdampf-Bund |
| Die Tiefe | Rostbuben | Schwarzdampf-Bund |
| Wissenschaftsbezirk | Chronophagen-Dominium | |
| Atoxic | Moorzirkel | Giesserei, Dominium |

Gegner halten mit der Kraft des Helden nur teilweise Schritt: beim Auftauchen und beim Bemerken waechst ihr Leben mit Macht hoch 0,65
(`HERO_MIGHT_SHARE`, enemy_sim.cpp). Man wird also spuerbar staerker, ohne dass Kaempfe bedeutungslos werden. Die Macht (`heroMight`,
skills.cpp) zaehlt Heldenstufe, Ausruestung, Angriff und kritische Treffer aus dem Faehigkeitsnetz und 3 % je Rang, Bruecke und Krone. Ein
frischer Held hat 1, Stufe 60 ohne Netz 3,4, Stufe 60 mit einem ausgebauten Pfad 7 bis 11. Titanen und Verbuendete rechnen mit derselben Macht, aber mit der Wurzel.

| Bot gegen 20 Gegner | Stufe 1 | Stufe 60 ohne Netz | Stufe 60 mit Pfad |
|---|---|---|---|
| Schuetze | 42 s | 29 s | 15 bis 24 s |
| Klinge | 66 s | 48 s | 25 bis 34 s |
| Ronin | 92 s | 57 s | 27 bis 53 s |
| Bollwerk | 115 s | 71 s | 31 bis 43 s |

Neu messen: `MM_HORDE_PROBE=<Klasse 0..4> mm_tests "Messprotokoll Zeit"`. Der Feldscher-Bot heilt fast nur und taugt nicht zum Vergleich.

**Testarena** (Esc, Entwickler, Testarena, oder Strg+H): ein leeres, ebenes Feld weit weg von der Stadt, die solange stillsteht. Auf Zuruf kommen
Horden von 10 bis 80 Gegnern (eine Fraktion oder gemischt, auch als wachsende Wellen, jede fuenfte mit Boss), bis zu fuenf gegnerische Helden
oder einer der Titanen. Beute, Erfahrung und Stufe bleiben in der Arena, gespeichert wird dort nichts. Wer gegen eine Horde faellt, steht wieder auf.
"Gegner greifen an: abwechselnd" laesst hoechstens drei Gegner zugleich angreifen und gibt Titanen laengere Pausen.
Ohne Fenster: `--simulate arena|arena-held|arena-titan --selbstkampf`, dazu `--abwechselnd`.
Jede Fraktion hat eine eigene Auftragskette auf ihrer Heimatkarte, die beim ersten Besuch beginnt. Was auf den Karten passiert,
bestimmen vor allem die [Weltereignisse](WELTEREIGNISSE.md).

Alle sechs Fraktionen (24 Gegner) sind fertig. **Rostbuben (Rustjack Scavengers)**, Hinterhalte, Fallen und Dampf:

| Gegner | id | Rang | Rolle |
|---|---|---|---|
| Schrottdieb | `junk_snatcher` | Gewoehnlich | lauert im Schrotthaufen, springt, wirft Schrott |
| Spaeher | `lookout` | Spezialist | haelt Abstand, wirft Signalkristalle, legt Fallen, alarmiert |
| Kesselbrecher | `boiler_bruiser` | Elite | Kesselschlag, Kesselramme (danach sofort Abdampf: seitlich weg, dann in den Ruecken), Abdampf; Signatur Ueberdruckgebruell |
| Viktor Brasshand, Schrottbaron | `scrap_baron` | Boss | Kanone, Schrottmagnet in Kesselbruch; Signatur Ueberdruck; Phasen bei 66 % und 33 % |

**Moorzirkel (Mirebound Circle)**, Verlangsamung und Nachwachsen:

| Gegner | id | Rang | Rolle |
|---|---|---|---|
| Mooskappling | `mossling` | Gewoehnlich | lauert als Moospolster, springt, Sporenstoss hinterlaesst einen Pfuhl |
| Schilfgaenger | `reedwalker` | Spezialist | haelt Abstand, Irrlichter und Schlickwuerfe, Wurzelschlingen, segnet verletzte Verbuendete |
| Moorwaechter | `bog_guardian` | Elite | Moorstampfer, Sumpfatem, Schlammwelle (Ring, zieht heran: dicht dran oder ganz weg); Signatur Wurzelschlaf (heilt sich gepanzert) |
| Thorne, Moorhueter | `mire_warden` | Boss | Irrlichtfaecher (sieben langsame Lichter, durch die Luecken), Wurzelgriff in Moorfaust, ruft Kapplinge; Signaturen Wurzelflut und Herz des Moores; Phasen bei 70 % und 35 % |

Alle vier wachsen nach, wenn sie einige Sekunden nicht getroffen werden, und heilen in ihren eigenen Pfuehlen: Gegner
herauslocken und dranbleiben.

**Aschenspul-Giesserei (Ashcoil Foundry)**, Panzerung und Ueberhitzen:

| Gegner | id | Rang | Rolle |
|---|---|---|---|
| Aschenkriecher | `ash_crawler` | Gewoehnlich | vierbeiniger Kessel: Rammstoss, Glutstoss mit Glutlache, Kesselsprung |
| Patrouillenautomat | `patrol_automaton` | Spezialist | haelt Abstand, Glutbolzen und Salven, Kohleminen, Werksalarm |
| Hochofenkoloss | `furnace_colossus` | Elite | Schlackenstampfer, Glutschneise (die Bahn brennt nach); Signatur Hochofenatem |
| Ignivar, Schmiedeherr | `forge_overlord` | Boss | Ambosshieb, Glutregen, Herzfeuer, Ring des Schmiedefeuers, ruft Kriecher; Signatur Kernentladung; Phasen bei 66 % und 33 % |

Ihre Panzerung schluckt Schaden von vorn: in den Ruecken gehen oder warten. Jeder Angriff heizt den Kessel auf (oranger
Balken). Ist er voll, steht der Gegner einige Sekunden still, die Panzerung offen, und nimmt deutlich mehr Schaden. Der
Schmiedeherr entlaedt danach seinen Kern: rechtzeitig weglaufen.

**Schwarzdampf-Bund (Blacksteam Covenant)**, Flueche und magische Barrieren:

| Gegner | id | Rang | Rolle |
|---|---|---|---|
| Akolyth | `covenant_acolyte` | Gewoehnlich | haelt Abstand, Seelenpfeile, Trauerlaterne mit Fluchlache, Schutzgebet |
| Schattenritter | `shadow_knight` | Spezialist | Schattenklinge, Schattensprung, Fluchsiegel (Fallen), Seelenernte |
| Bundwaechter | `covenant_sentinel` | Elite | Kolben, Schildstoss, Schutzwall, Sternsturm (fuenf Sterne fallen); Signatur Bannkreis |
| Vesper, Erzbischof des Bundes | `covenant_archon` | Boss | Laternenstrahl und -regen, Fluchwelle, Bundessegen, ruft Akolythen; Signatur Letztes Urteil; Phasen bei 68 % und 35 % |

Ihre Angriffe legen **Fluchmale** auf (violette Rauten ueber dem Lebensbalken): jedes Mal zehrt am Leben und laesst mehr
Schaden durch, das fuenfte entlaedt sich mit einem Schlag. Male vergehen, wenn eine Weile keines dazukommt, wenn ihr
Urheber faellt oder wenn man eine Barriere bricht. Jeder Gegner traegt eine **Barriere** (tuerkiser Balken, kreisende
Splitter), die allen Schaden schluckt. Bricht sie, wird sein Angriff unterbrochen, er taumelt einige Sekunden und nimmt
mehr Schaden; bleibt er danach ungetroffen, laedt sie sich wieder auf. Das Letzte Urteil des Erzbischofs holt vier Sekunden
aus: Barriere brechen oder weglaufen.

**Himmelsmessing-Korsaren (Skybrass Corsairs)**, Beweglichkeit und Verstaerkung aus der Luft:

| Gegner | id | Rang | Rolle |
|---|---|---|---|
| Deckmatrose | `sky_deckhand` | Gewoehnlich | Tauhieb, Enterhaken zieht heran, setzt mit einem Sprung ueber den Helden in seinen Ruecken |
| Gleiterspaeher | `glider_scout` | Spezialist | hebt ab, Blendkugeln, Bombenteppich und Sturzflug aus der Luft, springt am Boden zurueck |
| Entergardist | `boarding_guard` | Elite | Kolbenfaust, Entersprung (landet und schlaegt nach), ruft Matrosen in Frachtkapseln; Signatur Deckbrecher |
| Valcrest, Korsarenadmiral | `corsair_admiral` | Boss | Sphaerenhieb, Windschritt, Luftlandung, Fliegerstaffel; Signaturen Breitseite und Sturmanker; Phasen bei 66 % und 33 % |

Der **Gleiter** schwebt gut zwei Meter hoch: Geschosse und Flaechen treffen ihn, Nahkampf nur im Sprung. Genug Schaden im
Flug oder eine Betaeubung laesst ihn abstuerzen, dann liegt er einige Sekunden offen und nimmt mehr Schaden. **Kapseln** und
Breitseiten kuendigen sich als Kreise am Boden an; wo eine Kapsel aufschlaegt, steigt ein Korsar aus (hoechstens vier Helfer
je Rufer).

**Chronophagen-Dominium (Chronophage Dominion)**, Zeit, Teleport und Energieschilde:

| Gegner | id | Rang | Rolle |
|---|---|---|---|
| Zeitirrlicht | `time_wisp` | Gewoehnlich | schwebender Ringkoerper: Zeitsplitter, Nachhall (schlaegt zweimal ein), flackert auf Abstand |
| Leerenwaechter | `void_sentinel` | Spezialist | Barriere, Phasenschritt hinter den Helden mit Leerenstoss, Sekundenfaecher, Zeitblase |
| Zeitgolem | `time_golem` | Elite | Barriere, Stundenfaust, Zeitstrom (die Bahn schlaegt zweimal), Rueckspulung; Signatur Echoschlag (dreimal dieselbe Stelle) |
| Eonaris, Monarch der Chronophagen | `chronophage_monarch` | Boss | Zeigerhieb, Teleport, Glockenschlag, Stillstand, ruft Irrlichter; Signaturen Zeigersturz und Ungeschehen; Phasen bei 66 % und 33 % |

**Teleporte** zeigen ihren Ankunftsort als violetten Kreis. **Echos** schlagen an derselben Stelle noch einmal ein, der
dunklere Kreis bleibt so lange stehen. In einem **Zeitfeld** laufen eigene Abklingzeiten langsamer (Anzeige ZEIT STOCKT) und
die des Dominiums schneller. Beim **Zurueckspulen** kehrt der Gegner an den Ort und zu dem Leben von vor vier Sekunden zurueck:
seinen Schild rechtzeitig brechen verhindert es.

## Themen: Angreifer passen zum Ereignis

`assets/enemies/themes.json` legt Themen fest. Ein Ereignis, eine Stufe oder eine Welle nennt mit `"theme": "<id>"` eines davon
(siehe [Weltereignisse](WELTEREIGNISSE.md)); die Angreifer dieser Welle und die von ihnen gerufenen Helfer tauschen dann ein
bis zwei Faehigkeiten. Streifen und Ereignisse ohne Thema bleiben unveraendert. Leben, Werte, Grundangriff, Beute und
Zusammensetzung des Trupps aendern sich nie.

| Feld | Bedeutung |
|---|---|
| `id`, `name` | Kennung und Name |
| `colour` | Farbe der Pfuehle und Schwaden dieses Themas |
| `share` | Faktor auf den Schaden aller getauschten Faehigkeiten des Themas (0.3 bis 3) |
| `motes` | `rise`, `size`, `rate`, `glow`: Schwaden um die Angreifer und ueber ihren Pfuehlen |
| `overlays` | `enemy`, `replaces` (id der ersetzten Faehigkeit, nie der Grundangriff), `ability` (wie eine Faehigkeit), `share` (gemessener Ausgleich, 0.3 bis 3) |

Die neue Faehigkeit erbt `cooldown`, `heat`, `minPhase`, `signature`, `opener`, `stance` und, wenn sie nichts eigenes nennt,
`range`, `curse` und `ward`; `damage` darf sie nicht nennen. Der Lader rechnet den Schaden aus der ersetzten Faehigkeit
(Treffer je Einsatz, Nachhall, Pfuhl), verlangt ein sichtbares Ausholen und lehnt zu starke Pfuehle ab. Weil Rechnung und
Gefecht auseinanderliegen (Geschosse verfehlen, Fluchmale stapeln), stellen zwei Faktoren nach: `share` am Thema (an ganzen
Wellen gemessen) und `share` am einzelnen Tausch. `MM_THEME_PROBE=1 mm_tests "Messprotokoll Themen"` laesst je ein Ereignis
pro Thema an allen Orten mit und ohne Thema gegen einen laufenden Helden antreten (Ziel: 10 % Abweichung, dauert Minuten).
Der Test `Gegner: kein Gegner mit Thema ...` ist nur eine weite Schranke fuer den einzelnen Gegner (0.4 bis 1.6), denn
allein kaempft ein Gegner anders als im Trupp.
`"fleeing": true` erlaubt eine Faehigkeit auch einem fliehenden Dieb.

| Thema | Gegner: ersetzt -> neu |
|---|---|
| `sporen` | Mooskappling: Sporenstoss -> Sporenwolke; Schilfgaenger: Schlickwurf -> Wurzelschneise; Moorwaechter: Moorstampfer -> Wurzelkranz, Sumpfatem -> Sporenatem; Schrottdieb: Schrottwurf -> Sporensack |
| `dampf` | Aschenkriecher: Glutstoss -> Dampfstoss; Patrouillenautomat: Glutsalve -> Bruehstrahl; Hochofenkoloss: Schlackenstampfer -> Ventilstoss; Schrottdieb: Schrottwurf -> Ventilwurf; Spaeher: Signalladung -> Leitungsbruch; Kesselbrecher: Abdampf -> Bruehwelle, Kesselschlag -> Ventilbruch |
| `glut` | Aschenkriecher: Kesselsprung -> Glutsprung; Patrouillenautomat: Glutsalve -> Funkenregen; Hochofenkoloss: Schlackenstampfer -> Schlackenguss, Hochofenatem -> Funkensturm |
| `kult` | Akolyth: Trauerlaterne -> Kerzenkreis; Schattenritter: Seelenernte -> Siegelschnitt; Bundwaechter: Bannkreis -> Grosses Siegel |
| `maskerade` | Akolyth: Trauerlaterne -> Demaskierung; Schattenritter: Schattensprung -> Tanzschritt, Seelenernte -> Maskenwirbel; Bundwaechter: Bannkreis -> Maskenreigen |
| `zeit` | Zeitirrlicht: Nachhall -> Echokette, Flackern -> Sekundensprung; Leerenwaechter: Sekundenfaecher -> Nachbildschnitt; Zeitgolem: Zeitstrom -> Uhrenschlag |
| `entern` | Deckmatrose: Enterhaken -> Hakenschwarm; Gleiterspaeher: Bombenteppich -> Brandbomben; Entergardist: Deckbrecher -> Ankerwurf |
| `diebe` | Schrottdieb: Schrottwurf -> Rauchbombe; Spaeher: Signalladung -> Blendrauch, Schnappfalle -> Stolperdraht; Deckmatrose: Enterhaken -> Schlingentopf |

## Streifen statt Lager

Gegner stehen an keinem festen Ort. In jedem Gebiet, das eine Fraktion mit `presence` beansprucht, ziehen zufaellig
zusammengestellte Gruppen umher, auch durch die Strassen der Stadtbezirke. Der Zufall haengt nur am Startwert der
Simulation. Eine neue Gruppe entsteht ausser Sicht, abseits von Aufzuegen, anderen Gruppen, Wasser und Gebaeuden; sie
laeuft in Kolonne von Ziel zu Ziel, rastet kurz und loest sich auf, wenn alle Helden weit weg sind. Nach einer Niederlage
kommt nach `respawn` Sekunden eine andere. Gesuchte Auftragsgegner erscheinen haeufiger, die Auftragsanzeige nennt die
Entfernung zum naechsten. Wasserflaechen stehen in `assets/maps/<karte>/water.json` (`tools/extract_map_water.py`, nach
Aenderungen an einer Karte neu ausfuehren).

## Definitionsdatei

- `faction`: `id`, `name`, `motto`, `colour`, `fumes`, `sparks`, `pools` (Farben von Dunst, Funken und Pfuehlen), `hideout` (Requisit, aus dem Verborgene springen),
  `wardShard` (Requisit, das eine Barriere umkreist).
- `props`: `id`, `model`, dazu `spin` (Drehung im Flug), `light`, `colour`. Verstecke, Fallen und Geschosse nennen Requisiten nach `id`.
- `items`: `id`, `name`, `kind` (`material`, `quest`, `gear`), bei `gear` `power` (Zuwachs der Ausruestungsstaerke).
- `loot`: `id`, `coins` [von, bis], `drops` mit `item`, `chance` (0..1), `count` [von, bis].
- `enemies`:

| Feld | Bedeutung |
|---|---|
| `id`, `name`, `rank` | `rank`: `common`, `specialist`, `elite`, `boss` |
| `archetype` | `melee`, `ranged`, `magic` |
| `model`, `scale`, `species` | GLB unter `assets/`, Groesse, Bewegungsstil (`human`, `ratfolk`, `automaton`) |
| `body` | Woraus der Koerper ist, bestimmt den Klang eines Treffers: `flesh`, `plate`, `machine`, `wood`, `plant`, `stone`, `spirit`, `hull`; ohne Angabe Fleisch, bei Automaten Maschine |
| `health`, `partyHealth` | Leben; Zuschlag je weiterem Gruppenmitglied in 60 m (0.6 = +60 %) |
| `damage`, `defense` | Grundschaden; Verteidigung senkt Schaden um `defense / (defense + 60)` |
| `poise` | Anteil des Lebens, der am Stueck verloren gehen muss, bis der Gegner zusammenzuckt |
| `walk`, `run` | m/s |
| `aggro`, `ambush`, `assist`, `leash` | Radien in m: bemerken, aus dem Versteck springen, Verbuendete rufen, Verfolgung ab der Stelle, an der der Kampf begann |
| `patrol` | `kind` `wander` (`radius`), `route` (`route`: Punkte relativ zum Standort) oder `guard`; `pause` [von, bis]; gilt nur fuer einzeln gesetzte Gegner, Streifen folgen ihrer Gruppe |
| `preferred` | bevorzugter Kampfabstand [von, bis] |
| `xp`, `loot` | Erfahrung, Beutetabelle |
| `regeneration` | `rate` (Anteil des Lebens je Sekunde) nach `delay` Sekunden ohne Treffer |
| `armour` | `front`, `back` (Anteil des Schadens, den die Panzerung schluckt), `angle` (halber Winkel der Vorderseite) |
| `heat` | `gain` je Kampfsekunde, `cool` je ruhiger Sekunde, `seconds` und `exposed` (Dauer und Schadensfaktor ueberhitzt), `pool`, `cast` (Faehigkeit danach) |
| `barrier` | `strength` (Anteil des Lebens), `delay` und `recharge` (Sekunden ohne Treffer bis zum Aufladen, Dauer des Aufladens), `stagger` und `exposed` (Taumeln und Schadensfaktor nach dem Bruch) |
| `flight` | `seconds` (Dauer in der Luft), `rest` (Pause am Boden), `height`, `breakAt` (Lebensanteil, der im Flug zum Absturz fuehrt), `stagger` und `exposed` (Dauer und Schadensfaktor nach dem Absturz) |
| `stride` | Beinlaenge im Verhaeltnis zur Grundfigur, damit die Fuesse nicht rutschen |
| `posture`, `light` | Koerperhaltung ueber der Grundanimation, `hover` = Schwebehoehe in m; Licht an einem Knochen |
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
| `throw` | Geschosse | `missile` (Requisit), `count`, `spread`, `speed` |
| `lob`, `barrage` | Bogenwurf / mehrere Einschlaege | `missile`, `travel`, `radius`, `count`, `spread` |
| `vault` | Sprung ohne Bodenwarnung ueber das Ziel hinweg oder weg von ihm | `distance` (Meter hinter das Ziel, negativ: zurueck), `travel` |
| `airdrop` | Kapseln vom Himmel, aus denen Gegner steigen | wie `barrage`, dazu `summon`, `sky` |
| `blink` | Teleport, der Ankunftsort ist angekuendigt und trifft dort | `distance` (Meter hinter das Ziel, negativ: weg), `radius` |
| `rewind` | zurueck an Ort und Leben von vor vier Sekunden | `mend` (hoechstens so viel Leben), `radius`, `ward` |
| `trap` | Fallen zwischen Gegner und Ziel | `missile`, `count`, `radius`, `duration` |
| `summon` | ruft Gegner | `summon`, `count`, `distance` |
| `mend` | heilt verletzte Verbuendete der Fraktion und sich selbst ueber `duration` | `mend` (Anteil des Lebens), `radius`, `guard` |
| `rally` | staerkt Verbuendete | `radius`, `duration`, `guard`, `shield`, `ward` |

  Angekuendigte Faehigkeiten koennen mit `pool` einen Pfuhl hinterlassen: `seconds`, `radius`, `damage` (Faktor je Sekunde),
  `slow`, `mend` (Heilung der eigenen Fraktion, Anteil je Sekunde), `stall` (Anteil, um den Abklingzeiten der Helden stocken),
  `haste` (Beschleunigung der eigenen Fraktion). `echoes` und `echoGap` wiederholen angekuendigte Flaechen an derselben Stelle.

  Bei `lob`, `barrage` und `airdrop` laesst `sky` die Geschosse aus dieser Hoehe fallen statt aus der Hand des Gegners.

  Ueberall moeglich: `slow` + `slowTime`, `knockback` (negativ zieht heran), `opener`, `minPhase`, `then` (Folgefaehigkeit), `stance` (`air` nur im Flug, `ground` nur am Boden), `signature`, `heat` (Aufheizen je Einsatz),
  `curse` (Fluchmale: `marks` je Treffer, `seconds`, `drain` = Schadensfaktor je Mal und Sekunde, `weaken` = Mehrschaden je Mal,
  `burst` = Schadensfaktor der Entladung beim fuenften Mal), `ward` (Barriere als Anteil des Lebens; bei `rally` fuer alle
  Verbuendeten im Umkreis, sonst fuer den Gegner selbst waehrend des Ausholens).
- `faction.presence`: je `map` (Kartenschluessel) die Zahl der Gruppen (`groups`), die dort gleichzeitig unterwegs sind.
- `groups`: `id`, `name`, `members` (`enemy`, `count` [von, bis]), `maps` (`map`, `weight` = Haeufigkeit), `distance` [von, bis]
  (Abstand zum naechsten Aufzug), `limit` (gleichzeitig), `respawn` (Sekunden), `ambush` (Anteil, der im `hideout` lauert statt zu ziehen).
- `quests`: `id`, `name`, `text`, `map`, `kill` oder `collect`, `count`, `after` (Vorgaenger), `xp`, `coins`, `power`.

Animationsnamen fuer `anim`: siehe `ANIMS` in `game/content/enemy_defs.cpp`; die Posen stehen in `game/sim/enemy_anim.cpp`.
Das Ausholen wird auf `windup` gestreckt, der Treffer liegt also immer auf dem Animationsschlag.

### Eigene Bewegungen

Jeder Gegner hat eine Datei `assets/anims/enemies/<gegner>.json` mit einem Eintrag je Faehigkeit (deren `id`) sowie `ruhe`, `gang`, `treffer`
und `alarm`. `anim` bestimmt weiter Dauer und Schlagzeitpunkt, die Datei das Aussehen (`game/sim/enemy_motion.*`).

- Teile: `rumpf`, `kopf`, `arm_rechts`, `arm_links`, `stand`, `beine`, `koerper`, `vorderbeine`. Jeder Schluessel ist `[Zeit, Werte...]`.
- Zeit einer Faehigkeit: -1 bis 0 = Anteil des Ausholens, 0 = Schlag, 0 bis 1 = Anteil des Ausklangs. `ruhe`, `gang` und `treffer`
  laufen von 0 bis 1, `sekunden` ist die Dauer eines Durchlaufs. `"schlag": false` laesst den Schlag weich ankommen.
- Winkel in Grad, Wege in Metern. `stand` = tief, vor, seite, hoch, kreisel, becken; ein Kreisel endet bei 0 oder ganzen Umdrehungen.
- Alle Bewegungen als Bildstreifen: `--gegner <gegner|fraktion> --gegner-animation streifen`.
- Erscheinen und Taumeln teilen sich alle Gegner (`enemy_anim.cpp`).
- Jeder Gegner stirbt auf seine Weise: `tod` mit `sekunden`, `aufschlag` (Zeiten harter Landungen), `umfang` (wie dick der Rumpf liegt) und den Spuren von oben, dazu
  `knie` (Schenkel links, rechts, Knie links, rechts, gespreizt) und `gestalt` (breiter, hoeher, Glut oder negativ Frost, zerfallen, versunken in m). Die letzte Haltung bleibt.
  Bild und Klang dazu: `assets/effects/deaths/<gegner>.json`. Ansehen: `--gegner all --gegner-animation todesstreifen`.

## Modelle

Ein Blender-Skript je Gegner unter `tools/blender/enemies/<fraktion>/` (`enemy_kit.py`, `enemy_materials.py`), Vertrag wie in
`docs/ASSET_PIPELINE.md`: 19 Grundknochen (Laeufer mit `leg_{f,b}{l,r}_{1,2,3}` bekommen ihren eigenen Gang, `poseWalker`), dazu Mantel-, Schweif-, Sack- und Haengeknochen (`dangle_*`; `dangle_hand_l` haengt senkrecht aus der linken Hand, `hold_hand_l` haelt Stab oder Schild aufrecht, gleich wie der Arm steht, `dangle_hand_r` das Tau der rechten, `wing_l`/`wing_r` falten sich am Boden und spreizen sich im Flug, `orbit_<achse>_<knochen>_<n>` kreist, `float_<knochen>_<n>` wippt, `core` ersetzt den Koerper eines schwebenden Gegners), Netze `LOD0..LOD2`. Alle Gegner einer
Fraktion teilen einen Atlas (Albedo, Normale, ORM, Glut), also ein Material und wenige Zeichenaufrufe.

Alle Gegner stehen auf dem Koerper in `tools/blender/enemies/reference_body` (Stand 24.12.2026, 1,76 m). Der Koerper der Helden
wurde danach schlanker und kleiner; ein frischer Export aus `mm_charview` wuerde die Gegner schmaler machen. Der Sturmgolem ist auf dem
neueren Koerper gebaut: `MM_REFERENCE_BODY=<verz>/b0.obj` (aus `mm_charview --archetype 0 --naked --body-obj <verz>/b0.obj`).

Platz im Atlas (`unwrap`, `enemy_kit.py`): Gespiegelte Teile liegen auf demselben Feld, verdeckte Innenseiten bekommen ein Viertel der Schaerfe, der Kopf
mehr als der Rest. Das Skript meldet, wie viel der Kachel genutzt ist. Feines Moos kommt aus `moss` (`mirebound_common.py`), Zierlinien, Zifferblatt und Kolben aus
`inlay`, `dial` und `ram` (`chronophage_common.py`).

Obergrenzen in Dreiecken. LOD0 baut `enemy_kit.py` fuenfmal so fein wie im Skript angegeben (`NEAR_DETAIL`), die fernen Stufen genau nach Skript:

| | LOD0 | LOD1 | LOD2 |
|---|---|---|---|
| Schrottdieb | 90 000 | 6 500 | 1 800 |
| Spaeher | 110 000 | 8 000 | 2 200 |
| Kesselbrecher | 120 000 | 8 500 | 2 400 |
| Viktor Brasshand, Schrottbaron | 140 000 | 9 500 | 2 800 |
| Mooskappling | 90 000 | 6 500 | 1 800 |
| Schilfgaenger | 110 000 | 8 000 | 2 200 |
| Moorwaechter | 125 000 | 8 800 | 2 500 |
| Thorne, Moorhueter | 150 000 | 10 000 | 3 000 |
| Aschenkriecher | 65 000 | 4 800 | 1 500 |
| Patrouillenautomat | 90 000 | 6 500 | 2 000 |
| Hochofenkoloss | 120 000 | 8 600 | 2 500 |
| Ignivar, Schmiedeherr | 150 000 | 10 500 | 3 000 |
| Akolyth | 90 000 | 6 500 | 1 800 |
| Schattenritter | 110 000 | 8 000 | 2 200 |
| Bundwaechter | 125 000 | 8 800 | 2 500 |
| Vesper, Erzbischof des Bundes | 150 000 | 10 500 | 3 000 |
| Deckmatrose | 90 000 | 6 500 | 1 800 |
| Gleiterspaeher | 110 000 | 8 000 | 2 200 |
| Entergardist | 125 000 | 8 800 | 2 500 |
| Valcrest, Korsarenadmiral | 150 000 | 10 500 | 3 000 |
| Zeitirrlicht | 39 500 | 3 600 | 1 200 |
| Leerenwaechter | 110 000 | 8 000 | 2 200 |
| Zeitgolem | 125 000 | 8 800 | 2 500 |
| Eonaris, Monarch der Chronophagen | 150 000 | 10 500 | 3 000 |

    python tools/blender/enemies/rustjack/scrap_baron.py
    MM_PREVIEW=<verz> ...   # nur Vorschau rendern, vor dem Backen ansehen
    python tools/blender/enemies/rebake.py <fraktion> [--maps albedo,orm] [modell ...]   # Atlas aus den .blend auffrischen

## Ansehen und testen

    mmairpg --studio --gegner all --camera 0,-4,6.5
    mmairpg --studio --gegner scrap_baron --gegner-animation alle --camera 25,-1,9.6
    mmairpg --gegner lookout --gegner-animation schnappfalle
    mmairpg --studio --gegner glider_scout --gegner-animation fly
    mmairpg --map industriebezirk --party-size 1 --vorlauf 45 --streife   # hinter die naechste Streife stellen
    mmairpg --map aussenbezirk --simulate gegner --gegner boiler_bruiser --vorlauf 4
    mmairpg --map innenstadt --party-size 1 --vorlauf 40 --streife
    mm_tests Gegner:

## Eine weitere Fraktion

1. Skripte unter `tools/blender/enemies/<fraktion>/`, Vorschau gegen das Konzeptblatt pruefen, backen.
2. Fehlende Posen in `enemy_anim.cpp` (`SkillAnim` nach `Count`, Zeiten in `classes.cpp`, Name in `ANIMS`).
3. `assets/enemies/<fraktion>.json` anlegen; der Lader nimmt jede Datei des Ordners.
4. Je Gegner `assets/anims/enemies/<gegner>.json` mit allen Bewegungen (siehe oben).
5. `mm_tests Gegner:` und die Vorschaubilder oben.
