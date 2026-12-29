# Legendäres Aussehen der Weltbosse

Sieben Weltbosse, je eine Sammlung: vier Klassensets aus fünf Rüstungsteilen und ein Waffensatz. Zusammen 28 Sets,
140 Rüstungsteile und 28 Waffensätze. Fenster im Spiel: Taste **I**.

## Regeln

- **Nur Aussehen:** Legendäre Stücke haben keine Werte, keine Setwirkung und keine Merkmale. Fähigkeiten verändert allein das
  Netz der Entwicklung ([FAEHIGKEITEN.md](FAEHIGKEITEN.md)). Ein Test kämpft mit und ohne jeden Satz und verlangt denselben Ausgang.
- **Plätze:** Kopf, Schultern, Oberteil (mit Handschuhen), Beinkleid, Stiefel und Waffe. Der Rückenplatz gehört zu keinem Set, ein
  getragener Rucksack verdeckt die Zierde am Rücken. Sammlungen lassen sich frei mischen, die eigene Kleidung bleibt darunter unberührt.
- **Ronin:** Er trägt wie der Schütze mittlere Rüstung und zeigt deshalb dessen Sets. Seine Großkatana behält er, die Büchsen gehören dem Schützen.
- **Lichterspiel:** Wer alle fünf Rüstungsteile einer Sammlung zeigt, bekommt die Lichterscheinung ihres Bosses. Die Waffe zählt nicht mit.
- **Beute:** Wer am Kampf gegen einen Titanen beteiligt ist, bekommt eigene Beute nach Einsatzstufe (Bronze, Silber, Gold) und
  dazu Material des Bosses. Doppelte Stücke werden zu Material, fehlende lassen sich für Material eintauschen.
- **Entscheidung beim Server:** Das Fenster stellt nur Anfragen (`EquipmentRequest`); `EquipmentManager::check` antwortet.
- **Alte Spielstände:** Früher hatten die Stücke Werte und Stufen. Beim Laden bleibt jedes erbeutete Stück als Aussehen erhalten,
  Getragenes wird weiter gezeigt; Stufen verfallen.

## Namen

Die Kennungen in den Daten folgen dem englischen Auftrag, angezeigt werden die deutschen Namen.

### Vesper-Kollektion – Malachar, Erzbischof der Schwarzen Messe

Material: Vesperglas.

| Klasse | Set (Kennung) | Waffe (Kennung) |
|---|---|---|
| Schütze | Vesperschuetze (Vesper Marksman) | Seelenbohrer (Soulpiercer Rifle) |
| Bollwerk | Kathedralenbastion (Cathedral Bastion) | Hammer der Absolution und Sanktumsschild (Hammer Of Absolution) |
| Feldscher | Schleier der Gnade (Veil Of Mercy) | Laterne des Erloesers (Lantern Of The Redeemer) |
| Klinge | Stumme Litanei (Silent Litany) | Zwillingsklingen der Busse (Twin Blades Of Penance) |

### Hochofen-Kollektion – Ferrum, der Schmiedeherr

Material: Ofenherzglut.

| Klasse | Set (Kennung) | Waffe (Kennung) |
|---|---|---|
| Schütze | Ofenpirscher (Furnace Stalker) | Glutspulenbuechse (Embercoil Rifle) |
| Bollwerk | Schmiedeschwur-Koloss (Forgesworn Colossus) | Kolbenbrecher und Hochofenwall (Pistonbreaker) |
| Feldscher | Dampfchirurg (Steam Surgeon) | Kuehlstab der Erneuerung (Cooling Rod Of Renewal) |
| Klinge | Schlackenraeuber (Slag Reaver) | Zwillings-Tiegelklingen (Twin Crucible Blades) |

### Gezeiten-Kollektion – Aetherion, der Himmelsadmiral

Material: Sturmmessing.

| Klasse | Set (Kennung) | Waffe (Kennung) |
|---|---|---|
| Schütze | Koeniglicher Korsar (Royal Corsair) | Horizontbuechse (Horizon Rifle) |
| Bollwerk | Bastion des Admirals (Admirals Bastion) | Ankerfall und Flutwall (Anchorfall Hammer) |
| Feldscher | Flottenarzt (Fleet Physician) | Kompass der Genesung (Compass Of Restoration) |
| Klinge | Sturmenterer (Stormboarder) | Zwillings-Sturmsaebel (Twin Tempest Cutlasses) |

### Bergungs-Kollektion – Gildrax, der Schrottbaron

Material: Zahnkernschrott.

| Klasse | Set (Kennung) | Waffe (Kennung) |
|---|---|---|
| Schütze | Schrottlaeufer (Scrap Ranger) | Schrottsturm (Junkstorm Rifle) |
| Bollwerk | Eiserner Kriegsherr (Iron Warlord) | Zahnradbrecher und Geborgene Festung (Gearcrusher) |
| Feldscher | Oedlandingenieur (Wasteland Engineer) | Geborgener Lebensmotor (Reclaimed Life Engine) |
| Klinge | Schrottspringer (Scrapjack) | Zwillings-Zahnhauer (Twin Cogfang Cleavers) |

### Chronometer-Kollektion – Aeon, der Chronophagen-Monarch

Material: Stundensplitter.

| Klasse | Set (Kennung) | Waffe (Kennung) |
|---|---|---|
| Schütze | Chronometerjaeger (Chronometric Hunter) | Sekundenzeiger (Secondhand Rifle) |
| Bollwerk | Ewiger Waechter (Eternal Sentinel) | Pendelhammer und Epochenschild (Pendulum Hammer) |
| Feldscher | Hueter der Augenblicke (Keeper Of Moments) | Stab der wiederkehrenden Stunde (Staff Of The Returning Hour) |
| Klinge | Zeitphantom (Temporal Phantom) | Zwillings-Meridianklingen (Twin Meridian Blades) |

### Kupferwurzel-Kollektion – Mossgrave, Hueter des Moores

Material: Kupferwurzel.

| Klasse | Set (Kennung) | Waffe (Kennung) |
|---|---|---|
| Schütze | Gruenpfadfinder (Verdant Pathfinder) | Wurzelspulenbuechse (Rootcoil Rifle) |
| Bollwerk | Uralter Hainhueter (Ancient Grovekeeper) | Wildwurzelhammer und Kupferrindenschild (Wildroot Hammer) |
| Feldscher | Laternenpfleger (Lantern Tender) | Stab des Immerwuchses (Staff Of Evergrowth) |
| Klinge | Dornenlaeufer (Thornwalker) | Zwillings-Dornklingen (Twin Briar Blades) |

### Reaktor-Kollektion – Sanctum-09, die Reaktorkathedrale

Material: Gedaempfter Spaltkern.

| Klasse | Set (Kennung) | Waffe (Kennung) |
|---|---|---|
| Schütze | Reaktorschuetze (Reactor Marksman) | Kritische Spule (Critical Coil Rifle) |
| Bollwerk | Eindaemmungstitan (Containment Titan) | Kernbrecher und Reaktorschild (Corebreaker) |
| Feldscher | Kuehlmittelarchitekt (Coolant Architect) | Aetherkondensator (Aether Condenser Staff) |
| Klinge | Waermephantom (Thermal Phantom) | Zwillings-Fusionsklingen (Twin Fusion Blades) |

## Aufbau

| Aufgabe | Ort |
|---|---|
| Daten: Stücke, Sets, Bosse | `assets/legendary/<sammlung>.json` |
| Zahlen: Tauschpreise, Beute | `assets/legendary/balance.json` |
| `ItemDefinition`, `EquipmentSetDefinition`, strenger Lader | `game/sim/legendary_defs.*` |
| `EquipmentManager`: Besitz, Gezeigtes, Eintausch | `game/sim/equipment.*` |
| `BossLootTable`, `ContributionRewardManager` | `game/sim/legendary_rewards.*` |
| Speichern | `game/sim/save_game.*` |
| Darstellung am Helden | `game/content/relic_looks.*` |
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
mmairpg --class klinge --beute uhrwerkmonarch                # ganzes Set und Material zum Eintauschen (speichert nicht)
mmairpg --beute admiral --ui legenden,5                      # Fenster offen, Platz 0 bis 5
mmairpg --studio --licht voll --showcase klassen --legendaer hueter,2   # nur das Aussehen
mm_charview --archetype 1 --legendaer reaktorkoloss --out bild.png
mm_tests Legend --jobs 0 && mm_tests Relikte --jobs 0
```

Nach Änderungen an Farben oder Modellen die Bilder neu backen.
