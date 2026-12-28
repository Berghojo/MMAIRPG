# Musik (assets/music)

Zwoelf Schleifen und vierzehn Titanenthemen als Ogg Vorbis, stereo, 48 kHz, auf -18 dB gepegelt (`tools/audio_prep/music.py`). Nur **CC0 / Public Domain**; einzige Ausnahme sind die Titanenthemen (unten).
Fehlt eine Datei, bleibt ihre Stimmung ohne Musik. Der Dateiname gehoert zur Stimmung (`musicFile`, game/sim/music_director.hpp).
"Naht" heisst: Stille an den Enden entfernt und das Ende ueber 3 s in den Anfang ueberblendet; die uebrigen Stuecke sind
schon vom Autor nahtlos.

| Datei | Stueck | Autor | Quelle | Lizenz |
|-------|--------|-------|--------|--------|
| music_city.ogg | Steampunk music (Naht) | bertsz | https://opengameart.org/content/steampunk-music | CC0 1.0 |
| music_wild.ogg | Ruined City Theme | CleytonKauffman | https://opengameart.org/content/ruined-city-theme | CC0 1.0 |
| music_undercity.ogg | Factory ambiance (Naht) | yd | https://opengameart.org/content/factory-ambiance | CC0 1.0 |
| music_combat.ogg | Determined Pursuit (epic orchestra loop) | Emma_MA | https://opengameart.org/content/determined-pursuit-epic-orchestra-loop | CC0 1.0 |
| music_boss.ogg | Boss Battle Music | SubspaceAudio (Juhani Junkala) | https://opengameart.org/content/boss-battle-music | CC0 1.0 |
| music_titan.ogg | QaziJamJam (orchestral battle theme) (Naht) | Emma_MA | https://opengameart.org/content/qazijamjam-orchestral-battle-theme | CC0 1.0 |
| music_industry.ogg | Factorio Clone Music (Naht) | Pro Sensory | https://opengameart.org/content/factorio-clone-music | CC0 1.0 |
| music_harbour.ogg | Merchants and Sea Salt (Naht) | NBJDLukasAbsolute | https://opengameart.org/content/merchants-and-sea-salt | CC0 1.0 |
| music_depths.ogg | Dungeon Ambience (Naht) | yd | https://opengameart.org/content/dungeon-ambience | CC0 1.0 |
| music_science.ogg | The Relic Under the Ice (Naht) | Umplix | https://opengameart.org/content/the-relic-under-the-ice | CC0 1.0 |
| music_toxic.ogg | Horror Atmosphere: Post Apocalyptic Wastelands | SubspaceAudio (Juhani Junkala) | https://opengameart.org/content/horror-atmosphere | CC0 1.0 |
| music_night.ogg | Fantasy: Rising Moon (Naht) | RandomMind | https://opengameart.org/content/fantasy-rising-moon | CC0 1.0 |

## Titanenthemen (KI-komponiert)

`titan_<bezirk>.ogg` und `titan_<bezirk>_finale.ogg` hat [ACE-Step 1.5 XL Turbo](https://huggingface.co/ACE-Music/acestep-v15-xl-turbo-diffusers) komponiert
(Modell MIT, die Musik darf laut Hersteller kommerziell genutzt werden), nur aus den Beschreibungen in `tools/music/titan_themes.py`, ohne fremde Vorlage.
Verlangt ein Laden eine Angabe zu KI-Inhalten, gehoeren diese Stuecke hinein.
