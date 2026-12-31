# Musik (assets/music)

Drei fremde Schleifen (Kampf, Boss, Titan), fuenfzehn Bezirksstuecke und vierzehn Titanenthemen als Ogg Vorbis, stereo, 48 kHz, auf -18 dB gepegelt.
Fremde Stuecke (`tools/audio_prep/music.py`) nur **CC0 / Public Domain**; Bezirksstuecke und Titanenthemen sind KI-komponiert (unten).
Fehlt eine Datei, spielt ihr Ersatz (`standInFor`: nachts das Stueck des Tages) oder nichts. Der Dateiname gehoert zur Stimmung (`musicFile`, game/sim/music_director.hpp).
"Naht" heisst: Stille an den Enden entfernt und das Ende ueber 3 s in den Anfang ueberblendet; die uebrigen Stuecke sind
schon vom Autor nahtlos.

| Datei | Stueck | Autor | Quelle | Lizenz |
|-------|--------|-------|--------|--------|
| music_combat.ogg | Determined Pursuit (epic orchestra loop) | Emma_MA | https://opengameart.org/content/determined-pursuit-epic-orchestra-loop | CC0 1.0 |
| music_boss.ogg | Boss Battle Music | SubspaceAudio (Juhani Junkala) | https://opengameart.org/content/boss-battle-music | CC0 1.0 |
| music_titan.ogg | QaziJamJam (orchestral battle theme) (Naht) | Emma_MA | https://opengameart.org/content/qazijamjam-orchestral-battle-theme | CC0 1.0 |

## Bezirksstuecke und Titanenthemen (KI-komponiert)

`bezirk_<bezirk>.ogg` (Tag), `bezirk_<bezirk>_nacht.ogg` und `bezirk_unterstadt.ogg` sowie `titan_<bezirk>.ogg` und `titan_<bezirk>_finale.ogg` hat
[ACE-Step 1.5 XL SFT](https://huggingface.co/ACE-Music/acestep-v15-xl-sft-diffusers) komponiert (Modell MIT, die Musik darf laut Hersteller kommerziell genutzt werden),
nur aus den Beschreibungen in `tools/music/district_themes.py` und `tools/music/titan_themes.py`, ohne fremde Vorlage.
Verlangt ein Laden eine Angabe zu KI-Inhalten, gehoeren diese Stuecke hinein.
