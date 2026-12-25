# Legendäre Ausrüstung der Weltbosse

Sieben Weltbosse, je eine Sammlung: vier Klassensets aus fünf Rüstungsteilen und ein Waffensatz. Zusammen 28 Sets,
140 Rüstungsteile und 28 Waffensätze. Fenster im Spiel: Taste **I**.

## Regeln

- **Plätze:** Kopf, Schultern, Oberteil (mit Handschuhen), Beinkleid, Stiefel und Waffe. Die sechs Rüstungsplätze des
  Helden bleiben; der Rückenplatz gehört zu keinem Set, ein getragener Rucksack verdeckt die Zierde am Rücken.
- **Setwirkung:** 2 Teile = Passive der Sammlung, 4 Teile = Umbau einer Klassenfähigkeit, 5 Teile = Lichterscheinung
  (ohne Werte). Waffen zählen nicht zum Set; ihr Merkmal wirkt für sich. Stile und Bosse lassen sich frei mischen.
- **Reihenfolge der Fähigkeiten:** Grundfähigkeit, Ränge der Entwicklung, Waffe, Set, zeitweilige Zustände. Jede Stufe fügt
  hinzu; `ability_composer` lehnt Kombinationen ab, die einen Rang oder die Bewegung verdrängen. Was die Ausrüstung selbst anrichtet,
  lädt sie nicht wieder auf.
- **Beute:** Wer am Kampf gegen einen Titanen beteiligt ist, bekommt eigene Beute nach Einsatzstufe (Bronze, Silber, Gold) und
  dazu Material des Bosses. Doppelte Stücke werden zu Material, fehlende lassen sich für Material eintauschen.
- **Aufwerten:** fünf Stufen, Preis steht vorher im Fenster und muss bestätigt werden. Das Stück bleibt erhalten. Stufe 3 bringt
  Aufsätze an den Schultern, Stufe 5 das Medaillon.
- **Aussehen:** Jedes erbeutete Stück schaltet sein Aussehen frei. „Nur das Aussehen zeigen“ und „Garderobe zeigen“ ändern nie Werte,
  Setwirkung oder Merkmal. Vorhandene Kleidung bleibt unberührt.
- **Entscheidung beim Server:** Das Fenster stellt nur Anfragen (`EquipmentRequest`); `EquipmentManager::check` antwortet.

## Namen

Die Kennungen in den Daten folgen dem englischen Auftrag, angezeigt werden die deutschen Namen.

### Vesper-Kollektion – Erzbischof der Schwarzen Messe

Material: Vesperglas. Passive (2 Teile): **Seelenernte**.

| Klasse | Set (Kennung) | Waffe (Kennung) | Umbau mit 4 Teilen | Waffenmerkmal |
|---|---|---|---|---|
| Schütze | Vesperschuetze (Vesper Marksman) | Seelenbohrer (Soulpiercer Rifle) | Seelenecho (Aetherpuls) | Totenvesper |
| Bollwerk | Kathedralenbastion (Cathedral Bastion) | Hammer der Absolution und Sanktumsschild (Hammer Of Absolution) | Wanderndes Heiligtum (Eiserne Bastion) | Glockenschlag |
| Feldscher | Schleier der Gnade (Veil Of Mercy) | Laterne des Erloesers (Lantern Of The Redeemer) | Reinigender Puls (Genesungsbake) | Erloesung |
| Klinge | Stumme Litanei (Silent Litany) | Zwillingsklingen der Busse (Twin Blades Of Penance) | Trugbild der Litanei (Schattenschritt) | Letzter Vers |

### Hochofen-Kollektion – Der Schmiedeherr

Material: Ofenherzglut. Passive (2 Teile): **Glutader**.

| Klasse | Set (Kennung) | Waffe (Kennung) | Umbau mit 4 Teilen | Waffenmerkmal |
|---|---|---|---|---|
| Schütze | Ofenpirscher (Furnace Stalker) | Glutspulenbuechse (Embercoil Rifle) | Abstichwelle (Ueberdrucksalve) | Ueberhitzung |
| Bollwerk | Schmiedeschwur-Koloss (Forgesworn Colossus) | Kolbenbrecher und Hochofenwall (Pistonbreaker) | Druckwellenspur (Dampfansturm) | Kesseldruck |
| Feldscher | Dampfchirurg (Steam Surgeon) | Kuehlstab der Erneuerung (Cooling Rod Of Renewal) | Kuehlzone (Notfallbarriere) | Abschrecken |
| Klinge | Schlackenraeuber (Slag Reaver) | Zwillings-Tiegelklingen (Twin Crucible Blades) | Nachgluehen (Wirbelsturm) | Schmelzfluss |

### Gezeiten-Kollektion – Der Himmelsadmiral

Material: Sturmmessing. Passive (2 Teile): **Rueckenwind**.

| Klasse | Set (Kennung) | Waffe (Kennung) | Umbau mit 4 Teilen | Waffenmerkmal |
|---|---|---|---|---|
| Schütze | Koeniglicher Korsar (Royal Corsair) | Horizontbuechse (Horizon Rifle) | Fahrwasser (Sogschritt) | Breitseite in Fahrt |
| Bollwerk | Bastion des Admirals (Admirals Bastion) | Ankerfall und Flutwall (Anchorfall Hammer) | Zweite Woge (Bebenhammer) | Kielwasser |
| Feldscher | Flottenarzt (Fleet Physician) | Kompass der Genesung (Compass Of Restoration) | Frische Brise (Aetherinfusion) | Kurs der Hoffnung |
| Klinge | Sturmenterer (Stormboarder) | Zwillings-Sturmsaebel (Twin Tempest Cutlasses) | Dritte Klinge (Zwillingsbogen) | Boe |

### Bergungs-Kollektion – Der Schrottbaron

Material: Zahnkernschrott. Passive (2 Teile): **Altmetall**.

| Klasse | Set (Kennung) | Waffe (Kennung) | Umbau mit 4 Teilen | Waffenmerkmal |
|---|---|---|---|---|
| Schütze | Schrottlaeufer (Scrap Ranger) | Schrottsturm (Junkstorm Rifle) | Gehilfe aus Schrott (Uhrwerkdrohne) | Selbstbau |
| Bollwerk | Eiserner Kriegsherr (Iron Warlord) | Zahnradbrecher und Geborgene Festung (Gearcrusher) | Rueckstau (Kolbenschlag) | Notverschanzung |
| Feldscher | Oedlandingenieur (Wasteland Engineer) | Geborgener Lebensmotor (Reclaimed Life Engine) | Letzter Funke (Genesungsbake) | Hilfsaggregat |
| Klinge | Schrottspringer (Scrapjack) | Zwillings-Zahnhauer (Twin Cogfang Cleavers) | Blechdoppel (Phantomwacht) | Laeufer |

### Chronometer-Kollektion – Der Chronophagen-Monarch

Material: Stundensplitter. Passive (2 Teile): **Geborgte Sekunde**.

| Klasse | Set (Kennung) | Waffe (Kennung) | Umbau mit 4 Teilen | Waffenmerkmal |
|---|---|---|---|---|
| Schütze | Chronometerjaeger (Chronometric Hunter) | Sekundenzeiger (Secondhand Rifle) | Verspaeteter Schuss (Aetherpuls) | Dritter Schlag |
| Bollwerk | Ewiger Waechter (Eternal Sentinel) | Pendelhammer und Epochenschild (Pendulum Hammer) | Nachbeben (Bebenhammer) | Rueckschwung |
| Feldscher | Hueter der Augenblicke (Keeper Of Moments) | Stab der wiederkehrenden Stunde (Staff Of The Returning Hour) | Widerhall des Lichts (Laternenpuls) | Wiederkehr |
| Klinge | Zeitphantom (Temporal Phantom) | Zwillings-Meridianklingen (Twin Meridian Blades) | Tanz der Nachbilder (Finsternistanz) | Mittagslinie |

### Kupferwurzel-Kollektion – Der Hueter des Moores

Material: Kupferwurzel. Passive (2 Teile): **Zaehe Wurzel**.

| Klasse | Set (Kennung) | Waffe (Kennung) | Umbau mit 4 Teilen | Waffenmerkmal |
|---|---|---|---|---|
| Schütze | Gruenpfadfinder (Verdant Pathfinder) | Wurzelspulenbuechse (Rootcoil Rifle) | Wucherndes Feld (Druckfeld) | Wildwuchs |
| Bollwerk | Uralter Hainhueter (Ancient Grovekeeper) | Wildwurzelhammer und Kupferrindenschild (Wildroot Hammer) | Wurzelwall (Eiserne Bastion) | Bergende Wurzel |
| Feldscher | Laternenpfleger (Lantern Tender) | Stab des Immerwuchses (Staff Of Evergrowth) | Lebensspur (Lebenslinie) | Austrieb |
| Klinge | Dornenlaeufer (Thornwalker) | Zwillings-Dornklingen (Twin Briar Blades) | Dornensprung (Schattenschritt) | Dornensaat |

### Reaktor-Kollektion – Die Reaktorkathedrale

Material: Gedaempfter Spaltkern. Passive (2 Teile): **Kettenreaktion**.

| Klasse | Set (Kennung) | Waffe (Kennung) | Umbau mit 4 Teilen | Waffenmerkmal |
|---|---|---|---|---|
| Schütze | Reaktorschuetze (Reactor Marksman) | Kritische Spule (Critical Coil Rifle) | Energierelais (Ueberdrucksalve) | Kontrollierte Entladung |
| Bollwerk | Eindaemmungstitan (Containment Titan) | Kernbrecher und Reaktorschild (Corebreaker) | Eindaemmungswellen (Festungsprotokoll) | Notabschaltung |
| Feldscher | Kuehlmittelarchitekt (Coolant Architect) | Aetherkondensator (Aether Condenser Staff) | Restwaerme (Notfallbarriere) | Kondensat |
| Klinge | Waermephantom (Thermal Phantom) | Zwillings-Fusionsklingen (Twin Fusion Blades) | Wechselstrom (Finsternistanz) | Kritische Masse |

## Aufbau

| Aufgabe | Ort |
|---|---|
| Daten: Gegenstände, Sets, Merkmale, Bosse | `assets/legendary/<sammlung>.json` |
| Zahlen: Werte, Preise, Schwellen, Beute | `assets/legendary/balance.json` |
| `ItemDefinition`, `EquipmentSetDefinition`, strenger Lader | `game/sim/legendary_defs.*` |
| `EquipmentManager`, `EquipmentStatAggregator`, `SetBonusController`, `EquipmentUpgradeSystem`, `CosmeticAppearanceManager` | `game/sim/equipment.*` |
| `LegendaryEffectController` (Ladung und Auslösung im Kampf) | `game/sim/legendary_effects.cpp` |
| `BossLootTable`, `ContributionRewardManager` | `game/sim/legendary_rewards.*` |
| Speichern | `game/sim/save_game.*` |
| Aussehen (getrennt von den Werten) | `game/content/relic_looks.*` |
| Fenster: Zustand / Zeichnung | `game/ui/legendary_menu.*` / `game/legendary_view.cpp` |

Modelle (Blender, kein `.blend` abgelegt, die Skripte sind die Quelle):

| Teil | Skript | Ergebnis |
|---|---|---|
| Gewänder für Mann und Frau | `tools/blender/outfits/relic_sets.py` | `assets/models/outfits/<sammlung>_<klasse>_<teil>_{m,f}` |
| Kopfbedeckungen | `tools/blender/armour/relic_heads.py` | `assets/models/armour/<sammlung>_<klasse>_head.mmm` |
| Waffen und Schilde | `tools/blender/weapons/relic_weapons.py` | `assets/models/weapons/<sammlung>_<waffe>.mmm` |
| Bewegte Zierden | `tools/blender/relics/ornaments.py` | `assets/models/relics/` |
| Bilder im Fenster | `python3 tools/bake_legendary_icons.py` (braucht `mm_charview`) | `assets/legendary/icons.png` |

## Ausprobieren

```
mmairpg --class klinge --beute uhrwerkmonarch,5              # ganzes Set auf Stufe 5, Material und Kronen (speichert nicht)
mmairpg --beute admiral --ui legenden,5                      # Fenster offen, Platz 0 bis 5
mmairpg --studio --licht voll --showcase klassen --legendaer hueter,2   # nur das Aussehen
mm_charview --archetype 1 --legendaer reaktorkoloss --out bild.png
mm_tests Legend --jobs 0 && mm_tests Relikte --jobs 0
```

Nach Änderungen an Farben oder Modellen die Bilder neu backen.
