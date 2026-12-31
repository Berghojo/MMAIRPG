# Gesprochene Zeilen (assets/voice)

Alle Stimmen sind **KI-erzeugt**, keine Aufnahme stammt von einem Menschen und keine Stimme bildet eine bestimmte Person nach.
Das ist die einzige Ausnahme von der CC0-Regel in `assets/audio/LICENSES.md`.

| Teil | Quelle | Lizenz |
|---|---|---|
| Stimmen entworfen (`tools/voice/references/*.wav`) | [Qwen3-TTS-12Hz-1.7B-VoiceDesign](https://huggingface.co/Qwen/Qwen3-TTS-12Hz-1.7B-VoiceDesign), nur aus der Beschreibung `voice` in `lines.json`; `*_shout.wav` ist dieselbe Beschreibung, gerufen, `*_scold.wav` geschimpft, `*_rage.wav` in Wut; die Schreie ohne Worte (`cry` in `lines.json`) werden nach der erhobenen Vorlage derselben Stimme gesprochen | Apache 2.0 (Modell) |
| Zeilen gesprochen (`<stimme>/<zeile>_<n>.ogg`) | [Qwen3-TTS-12Hz-1.7B-Base](https://huggingface.co/Qwen/Qwen3-TTS-12Hz-1.7B-Base) mit der entworfenen Stimme als Vorlage | Apache 2.0 (Modell) |
| Stimmen von Gegnern, Verteidigern und Titanen (`cast` in `lines.json`) | dieselben Modelle, danach mit `tools/voice/voice_effects.py` verfremdet (Blech, Tiefe, Hall); nur eigene Rechnung, keine fremden Klaenge | Apache 2.0 (Modell) |
| Aussprache geprueft (nichts davon liegt im Spiel) | [whisper-small](https://huggingface.co/openai/whisper-small) | Apache 2.0 (Modell) |
| Gleiche Stimme je Figur geprueft (`tools/voice/same_voice.py`, nichts davon liegt im Spiel) | [wavlm-base-plus-sv](https://huggingface.co/microsoft/wavlm-base-plus-sv) | siehe Modellseite |
| Texte (`lines.json`) | fuer dieses Spiel geschrieben | wie das Projekt |

Verlangt ein Laden eine Angabe zu KI-Inhalten, gehoeren diese Stimmen hinein.

## Regeln

- Neue Stimmen nur aus einer Beschreibung entwerfen, nie nach der Aufnahme eines Menschen ohne dessen schriftliche Erlaubnis.
- Format: Ogg Vorbis, mono, 48 kHz (WAV mit 16 bit geht auch), hoechstens vier Aufnahmen je Zeile (`_0` bis `_3`, ohne Luecke).
- Erzeugen: `python tools/voice/generate_lines.py` (Abhaengigkeiten in `tools/voice/requirements.txt`), einzelne Zeilen mit
  `--speaker klinge_w --line eclipse_dance --again`. Eine fehlende Datei ist kein Fehler, die Zeile bleibt dann stumm; Sprechblasen gibt es nicht, ein Test verlangt deshalb jede Buergerzeile als Aufnahme.
