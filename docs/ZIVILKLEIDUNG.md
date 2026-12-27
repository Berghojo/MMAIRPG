# Zivilkleidung, Frisuren und NPC-Aussehen

Vorlagen: `concept/npc_kleidung_stadt.png`, `concept/npc_kleidung_aussen.png`, dazu `concept/rassen_klassen_uebersicht.png`.
Gesichter, Frisuren und Automatenkoepfe: `concept/gesichter_mensch_elf_zwerg.png`, `concept/gesichter_ratte_automat.png`. Dieses Dokument ist der Vertrag zwischen Assets, Daten, Darstellung und Editor.

## Grundsatz

Ein Zivilist ist keine modellierte Gesamtfigur, sondern aus geteilten Einzelteilen zusammengesetzt: Koerper (Rasse x Geschlecht),
Kopf, Frisur, Bart und je Kleidungsebene ein Mesh mit eigener Farbe. Zivilisten tragen weder Ruestung noch Waffen.

## Kleidungsebenen (von innen nach aussen)

`legs`, `shirt`, `footwear`, `waistcoat`, `jacket`, `apron`, `belt`, `gloves`, `neck`, `bag`, `head`

Jede Ebene hat hoechstens ein Teil. `jacket` deckt auch lange Maentel, Umhang, Robe und Laborkittel ab; `legs` auch Roecke und
Latzhosen; `neck` Halstuch, Schal und Krawatte; `bag` Taschen und Berufszubehoer; `head` Huete, Kapuzen, Kopftuecher, Brillen.

## Kleidungs-Assets

Je Teil und Geschlecht `assets/models/outfits/civil_<id>_{m,f}.mmm` + `.mmb` (+ `.blend`), ein Skript-Satz unter
`tools/blender/outfits/civil_*.py` auf `mm_garment.py`. Modelliert gegen den Referenzkoerper; Rassen werden beim Anpassen
(`fitGarment`) ueber den Koerper abgeleitet.

- Materialrollen: `PRIMARY` (Stoff/Grundfarbe des Teils), `ACCENT` (Zweitfarbe: Besatz, Futter, Flicken), `STRAP` (Leder),
  dazu fest `METAL`, `TRIM` (Messing), `GLOW` (Laternenlicht).
- Auftrag von der Haut aus (Meter), damit aeussere Ebenen innen liegende nicht durchstossen: legs 0.006, shirt 0.007,
  footwear 0.010, waistcoat 0.012, jacket 0.019, apron 0.024, belt 0.027, neck 0.022, bag 0.030.
- Drei LODs, Dreiecksbudget je Teil: LOD0 <= 30000 (der Export unterteilt nur Kanten, an denen sich die Flaeche biegt), LOD1 <= 1200, LOD2 <= 250.
- Offene Kleidung ist zweiseitig. Mantelschoesse und Roecke lassen hinten in der Mitte einen Schlitz fuer den Rattenschwanz
  (ab Guertellinie, unten >= 8 cm breit). Kragen enden vorn so tief, dass ein Zwergenbart darueber liegt.

## Teileliste

| Ebene | ids |
|---|---|
| shirt | shirt_plain, shirt_rolled, shirt_striped, blouse |
| legs | trousers_straight, trousers_cargo, breeches_puffed, skirt_long, skirt_layered, overalls |
| footwear | boots_tall, boots_work, shoes, wraps |
| waistcoat | waistcoat, waistcoat_high, vest_work |
| jacket | jacket_short, jacket_work, coat_long, coat_frock, coat_patched, coat_uniform, coat_lab, robe_cleric, cloak_travel |
| apron | apron_leather, apron_cloth |
| belt | belt_plain, belt_pouches, belt_tools |
| gloves | gloves_leather, gloves_long |
| neck | cravat, scarf_wrap, neckerchief, respirator |
| bag | satchel, shoulder_bag, basket, rope_coil, lantern, evac_pack, rescue_kit |
| head | top_hat, bowler, flat_cap, peaked_cap, brim_hat, feather_hat, headscarf, headband, hood, goggles, hardhat, helmet_rescue |

## Frisuren, Baerte, Automatenkoepfe

Geschnitzte Assets wie die vorhandenen (`tools/blender/heads`, `.mmh` unter `assets/models/heads/`), fest modelliert, ohne Zufall.
Jede Frisur hat LODs und eine Variante `<name>_hat` fuer Kopfbedeckungen (flach unter der Krempe, Laengen bleiben).

| Art | asset-name | Rasse |
|---|---|---|
| hair | hair_h_swept_short, hair_h_side_crop, hair_h_bun, hair_h_waves, hair_h_high_pony, hair_h_curls | human |
| hair | hair_e_long_straight, hair_e_half_up, hair_e_angular, hair_e_swept_braids, hair_e_crown_bun, hair_e_side_braid | elf |
| hair | hair_d_textured, hair_d_crest_braid, hair_d_swept_thick, hair_d_twin_braids, hair_d_crown, hair_d_tied_curls | dwarf |
| hair | mane_r_tuft, mane_r_crest, mane_r_braided, mane_r_shaggy, mane_r_side, mane_r_tied | ratfolk |
| beard | beard_c_short, beard_c_long, beard_c_braided, beard_c_moustache (Kinn frei = keine) | human, elf, dwarf |
| head | auto_riveted, auto_porcelain, auto_visor, auto_brass, auto_gearcrown, auto_engraved | automaton |

Zwergenkoepfe und Elfenohren wie in den vorhandenen Koepfen; Frisuren sitzen auf dem jeweiligen Kopf der Rasse und lassen Ohren
frei (Ratte: Ohren, Schnauze, Schnurrhaare).

## Gesichter

Je Rasse (human, elf, dwarf, ratfolk) und Geschlecht drei eigene Kopfformen nach den Blaettern, fuer NPCs und Spieler waehlbar:
`assets/models/heads/{human,elf,dwarf,rat}_{m,f}_{a,b,c}.mmh` (Knochenbau, Nase, Kiefer, Brauen, Lippen; bei Ratten Schnauze,
Wangenfell, Ohren und Fellzeichnung). Die bisherigen `<basis>_{m,f}.mmh` bleiben als Gesicht 0 und Rueckfall unveraendert.
Frisuren und Maehnen: `concept/frisuren_mensch_elf_zwerg.png`, `concept/frisuren_ratte_automat.png` (Reihenfolge wie in der
Tabelle oben; diese Blaetter sind massgeblich). Automaten haben neun Koepfe: die sechs der Tabelle nach dem Frisurenblatt
(Schaedelplatte, Porzellan, schweres Visier, Messingmaske, Zahnradkrone, Gravurmaske) und drei aus dem Gesichterblatt:
`auto_goggle` (runde Nietenbrille mit Gitter), `auto_gauge` (Kastenkopf mit zwei Anzeigen), `auto_lens` (zwei Linsen uebereinander).
`faces.json`: id, Name, Asset, Rasse, Geschlecht. Das Gesicht gehoert zur Identitaet (haengt nur am Seed).

## Daten (`assets/appearance/`)

JSON, strikt geladen (`json_reader.hpp`), Ids statt Indizes in gespeicherten Staenden, Listen nur am Ende erweitern.

- `clothing.json`: je Teil id, Name (deutsch), Ebene, Material je Rolle, Farbvarianten, verdeckte Hautregionen
  (`torso`, `upper_arms`, `forearms`, `hands`, `hips`, `thighs`, `shins`, `feet`), erlaubte Rassen und Geschlechter.
- `hair.json`, `beards.json`, `heads.json`: id, Name, Asset, Rassen.
- `outfits.json`: 42 Presets (7 Bezirke x 6 Berufe): id, Name, Bezirk, Beruf, je Ebene eine Liste gewichteter Teile
  (auch "keins"), Farbschema. Jeder Beruf ist allen Rassen und Geschlechtern offen.
- `phases.json`: je Weltlage, welche Ebenen ersetzt oder ergaenzt werden und wie stark die Kleidung verschmutzt ist.
- `named.json`: einzeln festgelegte Aussehen wichtiger NPCs.

## Weltlagen

`normal`, `awakening` (Evakuierungsgepaeck, Umhaenge, Schutzbrillen), `encounter` (Einsatzkraefte, Schutzkleidung),
`aftermath` (staubig, Rettungsgeraet), `reconstruction` (Schuerzen, Handschuhe, Werkzeuggurte), `restored` (Alltag).
Eine Lage aendert nur Kleidung und Verschmutzung: Rasse, Geschlecht, Gesicht, Farben von Haut und Haar, Frisur und Bart
bleiben am Seed haengen.
