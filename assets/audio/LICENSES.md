# Aufnahmen (assets/audio)

Vollstaendige CC0-1.0-Tonaufnahmen fuer alle 54 Spielklaenge (`Sfx::Count`,
einschliesslich aller 5 nahtlosen Schleifen) in `buildSoundBank` (engine/audio/sounds.cpp):
188 Dateien, eine Tabellenzeile je Datei. Keine Datei ist synthetisch gerendert.

## Regeln

- Nur **CC0 / Public Domain**. Jede Datei bekommt unten eine Zeile mit Quelle (URL),
  Autor und Lizenz.
- Format: WAV, mono, 48 kHz, 16 bit (der Lader nimmt auch 24 bit/float, Stereo und
  andere Raten und wandelt um, aber eingecheckt wird mono 48 kHz 16 bit).
- Name: `<sfxName>_<n>.wav`, n = 0, 1, 2 ... ohne Luecke, hoechstens 8
  (`MAX_RECORDED_VARIATIONS`); `sfxName` steht in engine/audio/sounds.cpp
  (z. B. `hit_metal_0.wav`). Mindestens 3 Varianten pro Klang.
- Schleifen (`loop_*`, `grenade_fuse_loop`) sind nahtlos per Equal-Power-Crossfade
  geschnitten und werden ebenfalls aus WAV-Dateien geladen (`LOOP_RMS = 0.1`).
- Downloads sind fremde Daten: in ein frisches Verzeichnis, Python nur mit `-I`,
  nichts daraus ausfuehren. Stille am Anfang abschneiden (der Klang muss sofort einsetzen).
- Pegel: Spitze hoechstens -1 dBFS. Der Lader gleicht nichts an, darum bekommt jede
  Aufnahme die Spitze, die die Synthese fuer diesen Klang setzt (`peak` in `synthesize`):
  Treffer/Landung 0.9 (-1 dBFS), Schritte 0.4-0.6, Schwuenge 0.5-0.71, UI 0.25-0.4,
  Gewehr 0.8, Granate 0.95, amb_clank 0.7. So bleibt die Mischung wie mit der Synthese.

## Bearbeitung

Alle Dateien: auf mono gemischt, auf 48 kHz umgerechnet (gefenstertes Sinc), DC/Rumpeln per
Hochpass (20 Hz, Gewehr 50 Hz, amb_clank 60 Hz) entfernt, Stille vorn abgeschnitten, Ende
weich ausgeblendet, auf die Spitze oben normalisiert, 16 bit. "x0.8" in der Tabelle heisst
mit Faktor 0.8 abgespielt (tiefer und laenger), "a + b" heisst zwei Aufnahmen uebereinander
(die zweite leiser), "0.82-1.44 s" heisst aus der Quelldatei ausgeschnitten. Mehrere
Varianten derselben Quelle unterscheiden sich durch Tonhoehe und die zweite Ebene.
"Variante x_0.wav x0.92" heisst: dritte Variante, die Aufnahme der ersten um den Faktor 0.92
umgerechnet (tiefer, laenger). Schleifen (`loop_*`) sind aus mehreren Aufnahmen geschichtet, je Schicht
auf die Schleifenlaenge gekachelt, mit Equal-Power-Crossfade nahtlos geschlossen und auf RMS 0.1 gepegelt.
Reproduzierbar mit `tools/audio_prep/decode.py` und `tools/audio_prep/rework.py`.

## Dateien

| Datei | Quelle | Autor | Lizenz |
|-------|--------|-------|--------|
| amb_clank_0.wav | Metal clang sounds: clang - Marker #2 x0.90 (https://opengameart.org/content/metal-clang-sounds) | HaelDB | CC0 1.0 |
| amb_clank_1.wav | Metal clang sounds: clang - Marker #5 x0.85 (https://opengameart.org/content/metal-clang-sounds) | HaelDB | CC0 1.0 |
| amb_clank_2.wav | Metal clang sounds: clang - Marker #7 x0.80 (https://opengameart.org/content/metal-clang-sounds) | HaelDB | CC0 1.0 |
| dodge_0.wav | "Swishes Sound Pack": swish-4.wav x0.8 + Kenney "RPG Audio": cloth1.ogg (https://opengameart.org/content/swishes-sound-pack, https://kenney.nl/assets/rpg-audio) | artisticdude, Kenney (kenney.nl) | CC0 1.0 |
| dodge_1.wav | "Swishes Sound Pack": swish-4.wav x0.85 + Kenney "RPG Audio": cloth2.ogg (https://opengameart.org/content/swishes-sound-pack, https://kenney.nl/assets/rpg-audio) | artisticdude, Kenney (kenney.nl) | CC0 1.0 |
| dodge_2.wav | "Swishes Sound Pack": swish-4.wav x0.9 + Kenney "RPG Audio": cloth3.ogg (https://opengameart.org/content/swishes-sound-pack, https://kenney.nl/assets/rpg-audio) | artisticdude, Kenney (kenney.nl) | CC0 1.0 |
| grenade_blast_0.wav | "25 CC0 bang / firework SFX": cannon_02.ogg + "Muffled Distant Explosion": NenadSimic_-_Muffled_Distant_Explosion.wav (https://opengameart.org/node/92774, https://opengameart.org/content/muffled-distant-explosion) | rubberduck, NenadSimic | CC0 1.0 |
| grenade_blast_1.wav | "25 CC0 bang / firework SFX": cannon_01.ogg + "Muffled Distant Explosion": NenadSimic_-_Muffled_Distant_Explosion.wav x0.9 (https://opengameart.org/node/92774, https://opengameart.org/content/muffled-distant-explosion) | rubberduck, NenadSimic | CC0 1.0 |
| grenade_blast_2.wav | "25 CC0 bang / firework SFX": cannon_04.ogg + "Muffled Distant Explosion": NenadSimic_-_Muffled_Distant_Explosion.wav x0.95 (https://opengameart.org/node/92774, https://opengameart.org/content/muffled-distant-explosion) | rubberduck, NenadSimic | CC0 1.0 |
| hit_automaton_0.wav | Kenney "Impact Sounds": impactPlate_heavy_000.ogg + Kenney "Impact Sounds": impactPunch_medium_000.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_automaton_1.wav | Kenney "Impact Sounds": impactPlate_heavy_001.ogg + Kenney "Impact Sounds": impactPunch_medium_001.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_automaton_2.wav | Kenney "Impact Sounds": impactPlate_heavy_002.ogg + Kenney "Impact Sounds": impactPunch_medium_002.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_automaton_3.wav | Kenney "Impact Sounds": impactPlate_heavy_003.ogg + Kenney "Impact Sounds": impactPunch_medium_003.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_automaton_4.wav | Kenney "Impact Sounds": impactPlate_heavy_004.ogg + Kenney "Impact Sounds": impactPunch_medium_004.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_flesh_0.wav | Kenney "Impact Sounds": impactPunch_heavy_000.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_flesh_1.wav | Kenney "Impact Sounds": impactPunch_heavy_001.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_flesh_2.wav | Kenney "Impact Sounds": impactPunch_heavy_002.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_flesh_3.wav | Kenney "Impact Sounds": impactPunch_heavy_003.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_flesh_4.wav | Kenney "Impact Sounds": impactPunch_heavy_004.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_metal_0.wav | Kenney "Impact Sounds": impactMetal_heavy_000.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_metal_1.wav | Kenney "Impact Sounds": impactMetal_heavy_001.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_metal_2.wav | Kenney "Impact Sounds": impactMetal_heavy_002.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_metal_3.wav | Kenney "Impact Sounds": impactMetal_heavy_003.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| hit_metal_4.wav | Kenney "Impact Sounds": impactMetal_heavy_004.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| land_0.wav | Kenney "Impact Sounds": impactSoft_heavy_000.ogg + Kenney "Impact Sounds": footstep_concrete_002.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| land_1.wav | Kenney "Impact Sounds": impactSoft_heavy_001.ogg + Kenney "Impact Sounds": footstep_concrete_003.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| land_2.wav | Kenney "Impact Sounds": impactSoft_heavy_002.ogg + Kenney "Impact Sounds": footstep_concrete_004.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| rifle_shot_0.wav | "Gunshots": Black_Powder.wav 0.12-0.74 s (https://opengameart.org/content/gunshots) | kurt | CC0 1.0 |
| rifle_shot_1.wav | "Gunshots": Black_Powder.wav 0.82-1.44 s (https://opengameart.org/content/gunshots) | kurt | CC0 1.0 |
| rifle_shot_2.wav | "Gunshots": Black_Powder.wav 1.52-2.14 s (https://opengameart.org/content/gunshots) | kurt | CC0 1.0 |
| rifle_shot_3.wav | "Gunshots": Black_Powder.wav 2.24-2.86 s (https://opengameart.org/content/gunshots) | kurt | CC0 1.0 |
| rifle_shot_4.wav | "Gunshots": Black_Powder.wav 2.94-3.56 s (https://opengameart.org/content/gunshots) | kurt | CC0 1.0 |
| shield_bash_0.wav | Kenney "Impact Sounds": impactPlate_medium_000.ogg + Kenney "Impact Sounds": impactSoft_heavy_001.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| shield_bash_1.wav | Kenney "Impact Sounds": impactPlate_medium_001.ogg + Kenney "Impact Sounds": impactSoft_heavy_002.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| shield_bash_2.wav | Kenney "Impact Sounds": impactPlate_medium_002.ogg + Kenney "Impact Sounds": impactSoft_heavy_003.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| shield_bash_3.wav | Kenney "Impact Sounds": impactPlate_medium_003.ogg + Kenney "Impact Sounds": impactSoft_heavy_004.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_automaton_0.wav | Metal footsteps on concrete: metal_steps_09.wav x0.62 + 33 metal clang sounds from cast iron pans: Marker #6 x0.50 (https://opengameart.org/content/metal-footsteps-on-concrete, https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | Thimras, Vertigon | CC0 1.0 |
| step_automaton_1.wav | Metal footsteps on concrete: metal_steps_10.wav x0.65 + 33 metal clang sounds from cast iron pans: Marker #6 x0.54 (https://opengameart.org/content/metal-footsteps-on-concrete, https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | Thimras, Vertigon | CC0 1.0 |
| step_automaton_2.wav | Metal footsteps on concrete: metal_steps_11.wav x0.68 + 33 metal clang sounds from cast iron pans: Marker #6 x0.58 (https://opengameart.org/content/metal-footsteps-on-concrete, https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | Thimras, Vertigon | CC0 1.0 |
| step_automaton_3.wav | Metal footsteps on concrete: metal_steps_23.wav x0.71 + 33 metal clang sounds from cast iron pans: Marker #6 x0.62 (https://opengameart.org/content/metal-footsteps-on-concrete, https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | Thimras, Vertigon | CC0 1.0 |
| step_automaton_4.wav | Metal footsteps on concrete: metal_steps_25.wav x0.74 + 33 metal clang sounds from cast iron pans: Marker #6 x0.66 (https://opengameart.org/content/metal-footsteps-on-concrete, https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | Thimras, Vertigon | CC0 1.0 |
| step_cobble_0.wav | Kenney "Impact Sounds": footstep_concrete_000.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_cobble_1.wav | Kenney "Impact Sounds": footstep_concrete_001.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_cobble_2.wav | Kenney "Impact Sounds": footstep_concrete_002.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_cobble_3.wav | Kenney "Impact Sounds": footstep_concrete_003.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_cobble_4.wav | Kenney "Impact Sounds": footstep_concrete_004.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_grass_0.wav | Kenney "Impact Sounds": footstep_grass_000.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_grass_1.wav | Kenney "Impact Sounds": footstep_grass_001.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_grass_2.wav | Kenney "Impact Sounds": footstep_grass_002.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_grass_3.wav | Kenney "Impact Sounds": footstep_grass_003.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_grass_4.wav | Kenney "Impact Sounds": footstep_grass_004.ogg (https://kenney.nl/assets/impact-sounds) | Kenney (kenney.nl) | CC0 1.0 |
| step_grate_0.wav | Metal footsteps on concrete: metal_steps_03.wav x0.94 (https://opengameart.org/content/metal-footsteps-on-concrete) | Thimras | CC0 1.0 |
| step_grate_1.wav | Metal footsteps on concrete: metal_steps_08.wav x0.97 (https://opengameart.org/content/metal-footsteps-on-concrete) | Thimras | CC0 1.0 |
| step_grate_2.wav | Metal footsteps on concrete: metal_steps_17.wav (https://opengameart.org/content/metal-footsteps-on-concrete) | Thimras | CC0 1.0 |
| step_grate_3.wav | Metal footsteps on concrete: metal_steps_21.wav x1.03 (https://opengameart.org/content/metal-footsteps-on-concrete) | Thimras | CC0 1.0 |
| step_grate_4.wav | Metal footsteps on concrete: metal_steps_24.wav x1.06 (https://opengameart.org/content/metal-footsteps-on-concrete) | Thimras | CC0 1.0 |
| swing1_0.wav | "Swishes Sound Pack": swish-10.wav x0.9 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing1_1.wav | "Swishes Sound Pack": swish-11.wav x0.9 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing1_2.wav | "Swishes Sound Pack": swish-12.wav x0.9 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing2_0.wav | "Swishes Sound Pack": swish-1.wav x0.82 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing2_1.wav | "Swishes Sound Pack": swish-6.wav x0.82 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing2_2.wav | "Swishes Sound Pack": swish-9.wav x0.82 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing3_0.wav | "Swishes Sound Pack": swish-3.wav x0.75 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing3_1.wav | "Swishes Sound Pack": swish-7.wav x0.75 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing3_2.wav | "Swishes Sound Pack": swish-8.wav x0.75 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_cleaver_0.wav | "Swishes Sound Pack": swish-3.wav x0.68 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_cleaver_1.wav | "Swishes Sound Pack": swish-7.wav x0.65 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_cleaver_2.wav | "Swishes Sound Pack": swish-8.wav x0.7 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_cleaver_3.wav | "Swishes Sound Pack": swish-9.wav x0.66 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_sabre_0.wav | "Swishes Sound Pack": swish-13.wav x0.95 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_sabre_1.wav | "Swishes Sound Pack": swish-5.wav x0.95 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_sabre_2.wav | "Swishes Sound Pack": swish-2.wav x0.95 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_sabre_3.wav | "Swishes Sound Pack": swish-4.wav x0.95 (https://opengameart.org/content/swishes-sound-pack) | artisticdude | CC0 1.0 |
| swing_staff_0.wav | "3 melee sounds": melee_sound.wav x0.88 (https://opengameart.org/content/3-melee-sounds) | remaxim, nach qubodup | CC0 1.0 |
| swing_staff_1.wav | "3 melee sounds": melee_sound.wav x0.96 (https://opengameart.org/content/3-melee-sounds) | remaxim, nach qubodup | CC0 1.0 |
| swing_staff_2.wav | "3 melee sounds": melee_sound.wav x1.04 (https://opengameart.org/content/3-melee-sounds) | remaxim, nach qubodup | CC0 1.0 |
| swing_staff_3.wav | "3 melee sounds": melee_sound.wav x0.92 (https://opengameart.org/content/3-melee-sounds) | remaxim, nach qubodup | CC0 1.0 |
| ui_denied_0.wav | Kenney "UI Audio": switch20.ogg x0.85 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_denied_1.wav | Kenney "UI Audio": switch21.ogg x0.85 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_denied_2.wav | Kenney "UI Audio": switch24.ogg x0.85 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_panel_close_0.wav | Kenney "UI Audio": switch18.ogg x0.92 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_panel_close_1.wav | Kenney "UI Audio": switch32.ogg x0.92 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_panel_close_2.wav | Kenney "UI Audio": switch30.ogg x0.92 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_panel_open_0.wav | Kenney "UI Audio": switch16.ogg x1.05 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_panel_open_1.wav | Kenney "UI Audio": switch31.ogg x1.05 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_panel_open_2.wav | Kenney "UI Audio": switch23.ogg x1.05 (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_skill_0.wav | Kenney "UI Audio": switch22.ogg (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_skill_1.wav | Kenney "UI Audio": switch26.ogg (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_skill_2.wav | Kenney "UI Audio": switch27.ogg (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_target_0.wav | Kenney "UI Audio": switch13.ogg (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_target_1.wav | Kenney "UI Audio": switch14.ogg (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| ui_target_2.wav | Kenney "UI Audio": switch12.ogg (https://kenney.nl/assets/ui-audio) | Kenney (kenney.nl) | CC0 1.0 |
| kill_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| kill_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| kill_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| skill_taunt_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | aijikl, HaelDB | CC0 1.0 |
| skill_taunt_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | aijikl, HaelDB | CC0 1.0 |
| skill_guard_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | aijikl, HaelDB | CC0 1.0 |
| skill_guard_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | aijikl, HaelDB | CC0 1.0 |
| skill_charge_0.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | XilliX, aijikl | CC0 1.0 |
| skill_charge_1.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | XilliX, aijikl | CC0 1.0 |
| skill_vent_0.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | XilliX, aijikl | CC0 1.0 |
| skill_vent_1.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | XilliX, aijikl | CC0 1.0 |
| skill_heal_0.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) | OpenGameArt CC0 contributor | CC0 1.0 |
| skill_heal_1.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) | OpenGameArt CC0 contributor | CC0 1.0 |
| skill_heal_area_0.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | OpenGameArt CC0 contributor, HaelDB | CC0 1.0 |
| skill_heal_area_1.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | OpenGameArt CC0 contributor, HaelDB | CC0 1.0 |
| skill_shot_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | aijikl, XilliX | CC0 1.0 |
| skill_shot_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | aijikl, XilliX | CC0 1.0 |
| skill_shot_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "50 CC0 Sci-Fi SFX" (https://opengameart.org/content/50-cc0-sci-fi-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | aijikl, VividLegends, XilliX | CC0 1.0 |
| skill_leap_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | aijikl, HaelDB | CC0 1.0 |
| skill_leap_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | aijikl, HaelDB | CC0 1.0 |
| skill_spin_0.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | HaelDB | CC0 1.0 |
| skill_spin_1.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | HaelDB | CC0 1.0 |
| skill_bleed_0.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | HaelDB, aijikl | CC0 1.0 |
| skill_bleed_1.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | HaelDB, aijikl | CC0 1.0 |
| skill_empower_0.wav | "50 CC0 Sci-Fi SFX" (https://opengameart.org/content/50-cc0-sci-fi-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | VividLegends, XilliX | CC0 1.0 |
| skill_empower_1.wav | "50 CC0 Sci-Fi SFX" (https://opengameart.org/content/50-cc0-sci-fi-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | VividLegends, XilliX | CC0 1.0 |
| skill_grenade_throw_0.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | HaelDB, aijikl | CC0 1.0 |
| skill_grenade_throw_1.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | HaelDB, aijikl | CC0 1.0 |
| skill_backjump_0.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | XilliX, aijikl | CC0 1.0 |
| skill_backjump_1.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | XilliX, aijikl | CC0 1.0 |
| heal_tick_0.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) | OpenGameArt CC0 contributor | CC0 1.0 |
| heal_tick_1.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) | OpenGameArt CC0 contributor | CC0 1.0 |
| heal_tick_2.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) | OpenGameArt CC0 contributor | CC0 1.0 |
| telegraph_warn_0.wav | "Steam Whistle" (https://opengameart.org/content/steam-whistle) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | ulf, aijikl | CC0 1.0 |
| telegraph_warn_1.wav | "Steam Whistle" (https://opengameart.org/content/steam-whistle) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | ulf, aijikl | CC0 1.0 |
| telegraph_boss_0.wav | "Steam Whistle" (https://opengameart.org/content/steam-whistle) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | ulf, aijikl | CC0 1.0 |
| telegraph_boss_1.wav | "Steam Whistle" (https://opengameart.org/content/steam-whistle) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | ulf, aijikl | CC0 1.0 |
| ricochet_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| ricochet_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| ricochet_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| amb_drip_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| amb_drip_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| amb_drip_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| amb_groan_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| amb_groan_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| dodge_automaton_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | aijikl, XilliX | CC0 1.0 |
| dodge_automaton_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | aijikl, XilliX | CC0 1.0 |
| dodge_automaton_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | aijikl, XilliX | CC0 1.0 |
| spark_heal_0.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | OpenGameArt CC0 contributor, HaelDB | CC0 1.0 |
| spark_heal_1.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | OpenGameArt CC0 contributor, HaelDB | CC0 1.0 |
| spark_heal_2.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | OpenGameArt CC0 contributor, HaelDB | CC0 1.0 |
| spark_heal_3.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | OpenGameArt CC0 contributor, HaelDB | CC0 1.0 |
| cleaver_finisher_0.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | HaelDB | CC0 1.0 |
| cleaver_finisher_1.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) | HaelDB | CC0 1.0 |
| cleaver_second_hit_0.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| cleaver_second_hit_1.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| cleaver_second_hit_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| cleaver_second_hit_3.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | aijikl | CC0 1.0 |
| rifle_vent_0.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | XilliX | CC0 1.0 |
| rifle_vent_1.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) | XilliX | CC0 1.0 |
| grenade_fuse_loop_0.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) | XilliX, aijikl | CC0 1.0 |
| loop_world_0.wav | windy ambient noise: windy_ambiance_0.ogg 40.0-62.0 s (nahtlos, Equal-Power-Crossfade) (https://opengameart.org/content/windy-ambient-noise) | Some Weirdo | CC0 1.0 |
| loop_city_0.wav | Steamboat Engine Sound: steamboat_engine.wav + Steam boiler sound loop: generator_loop.wav 2.0-22.0 s + Crowd Shouting/Speaking Ambience: crowd_shouting_0.ogg 4.0-26.0 s + 30 CC0 SFX loops: machine_08.ogg + windy ambient noise: windy_ambiance_0.ogg 100.0-125.0 s (nahtlos, Equal-Power-Crossfade) (https://opengameart.org/content/steamboat-engine-sound, https://opengameart.org/content/steam-boiler-sound-loop, https://opengameart.org/content/crowd-shoutingspeaking-ambience, https://opengameart.org/content/30-cc0-sfx-loops, https://opengameart.org/content/windy-ambient-noise) | aryansihan2004, bart, StarNinjas, rubberduck, Some Weirdo | CC0 1.0 |
| loop_undercity_0.wav | Loopable Dungeon Ambience: dungeon_ambient_1_0.ogg 66.0-90.0 s + 30 CC0 SFX loops: water_flowing.ogg + Low Rumbling: low-rumbling-176033.mp3 2.0-20.0 s (nahtlos, Equal-Power-Crossfade) (https://opengameart.org/content/loopable-dungeon-ambience, https://opengameart.org/content/30-cc0-sfx-loops, https://opengameart.org/content/low-rumbling) | IgnasD, rubberduck, Musheran | CC0 1.0 |
| loop_vent_0.wav | Steam boiler sound loop: generator_loop.wav 1.0-21.0 s + 30 CC0 SFX loops: pump_01.ogg + 30 CC0 SFX loops: noise_01.ogg (nahtlos, Equal-Power-Crossfade) (https://opengameart.org/content/steam-boiler-sound-loop, https://opengameart.org/content/30-cc0-sfx-loops) | bart, rubberduck | CC0 1.0 |
| loop_vent_1.wav | 30 CC0 SFX loops: machine_08.ogg + 30 CC0 SFX loops: pump_02.ogg + 30 CC0 SFX loops: machine_06.ogg + 30 CC0 SFX loops: noise_02.ogg (nahtlos, Equal-Power-Crossfade) (https://opengameart.org/content/30-cc0-sfx-loops) | rubberduck | CC0 1.0 |
| leg_bollwerk_chime_0.wav | Bell dings/chimes: bell_ding1.wav x0.75 + 33 metal clang sounds from cast iron pans: Marker #5 x0.60 (https://opengameart.org/content/bell-dingschimes, https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | PWL, Vertigon | CC0 1.0 |
| leg_bollwerk_chime_1.wav | Bell dings/chimes: bell_ding3.wav x0.65 + 33 metal clang sounds from cast iron pans: Marker #10 x0.60 (https://opengameart.org/content/bell-dingschimes, https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | PWL, Vertigon | CC0 1.0 |
| leg_bollwerk_chime_2.wav | Bell dings/chimes: bell_ding2.wav x0.70 + 33 metal clang sounds from cast iron pans: Marker #5 x0.60 (https://opengameart.org/content/bell-dingschimes, https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | PWL, Vertigon | CC0 1.0 |
| leg_feldscher_resonance_0.wav | Ghostly Humming: ghostly_humming.wav 4.0-5.4 s + Bell dings/chimes: bell_ding4.wav x0.55 (https://opengameart.org/content/ghostly-humming, https://opengameart.org/content/bell-dingschimes) | thatstoopcforme, PWL | CC0 1.0 |
| leg_feldscher_resonance_1.wav | Ghostly Humming: ghostly_humming.wav 21.0-22.4 s + Bell dings/chimes: bell_ding4.wav x0.61 (https://opengameart.org/content/ghostly-humming, https://opengameart.org/content/bell-dingschimes) | thatstoopcforme, PWL | CC0 1.0 |
| leg_feldscher_resonance_2.wav | Ghostly Humming: ghostly_humming.wav 39.0-40.4 s + Bell dings/chimes: bell_ding4.wav x0.67 (https://opengameart.org/content/ghostly-humming, https://opengameart.org/content/bell-dingschimes) | thatstoopcforme, PWL | CC0 1.0 |
| leg_klinge_whisper_0.wav | 20 Sword Sound Effects: sword.3.wav x0.85 + Bell dings/chimes: bell_ding4.wav x1.60 (https://opengameart.org/content/20-sword-sound-effects-attacks-and-clashes, https://opengameart.org/content/bell-dingschimes) | StarNinjas, PWL | CC0 1.0 |
| leg_klinge_whisper_1.wav | 20 Sword Sound Effects: sword.6.wav x0.80 + Bell dings/chimes: bell_ding4.wav x1.80 (https://opengameart.org/content/20-sword-sound-effects-attacks-and-clashes, https://opengameart.org/content/bell-dingschimes) | StarNinjas, PWL | CC0 1.0 |
| leg_klinge_whisper_2.wav | 20 Sword Sound Effects: sword.7.wav x0.90 + Bell dings/chimes: bell_ding4.wav x2.00 (https://opengameart.org/content/20-sword-sound-effects-attacks-and-clashes, https://opengameart.org/content/bell-dingschimes) | StarNinjas, PWL | CC0 1.0 |
| leg_schuetze_hum_0.wav | Steam boiler sound loop: generator_loop.wav 3.0-4.2 s + (defect) motor loop: fan_interval.wav (https://opengameart.org/content/steam-boiler-sound-loop, https://opengameart.org/content/defect-motor-loop) | bart, qubodup | CC0 1.0 |
| leg_schuetze_hum_1.wav | Steam boiler sound loop: generator_loop.wav 9.0-10.2 s + (defect) motor loop: fan_interval.wav 0.3-1.3 s (https://opengameart.org/content/steam-boiler-sound-loop, https://opengameart.org/content/defect-motor-loop) | bart, qubodup | CC0 1.0 |
| leg_schuetze_hum_2.wav | Steam boiler sound loop: generator_loop.wav 15.0-16.2 s + (defect) motor loop: fan_interval.wav 0.6-1.6 s (https://opengameart.org/content/steam-boiler-sound-loop, https://opengameart.org/content/defect-motor-loop) | bart, qubodup | CC0 1.0 |
| amb_clank_3.wav | 33 metal clang sounds from cast iron pans: Marker #10 x0.75 (https://opengameart.org/content/33-metal-clang-sounds-cast-iron-pans) | Vertigon | CC0 1.0 |
| amb_groan_2.wav | Metal Interactions: metal_swing1.wav x0.60 (https://opengameart.org/content/metal-interactions) | TinyWorlds | CC0 1.0 |
| skill_taunt_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack); Variante skill_taunt_0.wav x0.92 | aijikl, HaelDB | CC0 1.0 |
| skill_guard_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack); Variante skill_guard_0.wav x0.92 | aijikl, HaelDB | CC0 1.0 |
| skill_charge_2.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx); Variante skill_charge_0.wav x0.92 | XilliX, aijikl | CC0 1.0 |
| skill_vent_2.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx); Variante skill_vent_0.wav x0.92 | XilliX, aijikl | CC0 1.0 |
| skill_heal_2.wav | "Cure Magic" (https://opengameart.org/content/cure-magic); Variante skill_heal_0.wav x0.92 | OpenGameArt CC0 contributor | CC0 1.0 |
| skill_heal_area_2.wav | "Cure Magic" (https://opengameart.org/content/cure-magic) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack); Variante skill_heal_area_0.wav x0.92 | OpenGameArt CC0 contributor, HaelDB | CC0 1.0 |
| skill_leap_2.wav | "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx) + "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack); Variante skill_leap_0.wav x0.92 | aijikl, HaelDB | CC0 1.0 |
| skill_spin_2.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack); Variante skill_spin_0.wav x0.92 | HaelDB | CC0 1.0 |
| skill_bleed_2.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx); Variante skill_bleed_0.wav x0.92 | HaelDB, aijikl | CC0 1.0 |
| skill_empower_2.wav | "50 CC0 Sci-Fi SFX" (https://opengameart.org/content/50-cc0-sci-fi-sfx) + "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds); Variante skill_empower_0.wav x0.92 | VividLegends, XilliX | CC0 1.0 |
| skill_grenade_throw_2.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx); Variante skill_grenade_throw_0.wav x0.92 | HaelDB, aijikl | CC0 1.0 |
| skill_backjump_2.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx); Variante skill_backjump_0.wav x0.92 | XilliX, aijikl | CC0 1.0 |
| rifle_vent_2.wav | "Steam Release Sounds" (https://opengameart.org/content/steam-release-sounds); Variante rifle_vent_0.wav x0.92 | XilliX | CC0 1.0 |
| cleaver_finisher_2.wav | "RPG Sound Pack" (https://opengameart.org/content/rpg-sound-pack); Variante cleaver_finisher_0.wav x0.92 | HaelDB | CC0 1.0 |
| telegraph_warn_2.wav | "Steam Whistle" (https://opengameart.org/content/steam-whistle) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx); Variante telegraph_warn_0.wav x0.92 | ulf, aijikl | CC0 1.0 |
| telegraph_boss_2.wav | "Steam Whistle" (https://opengameart.org/content/steam-whistle) + "100 CC0 SFX" (https://opengameart.org/content/100-cc0-sfx); Variante telegraph_boss_0.wav x0.92 | ulf, aijikl | CC0 1.0 |
