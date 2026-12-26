# Audio-Aufbereitung (assets/audio)

Skripte, mit denen die CC0-Aufnahmen in `assets/audio` geschnitten, gepegelt und geschichtet wurden
(Stand feat/audio-recordings). Nur Standardbibliothek + System-libsndfile (ctypes); immer mit `python3 -I`
ausfuehren, Downloads in einem eigenen Verzeichnis ausserhalb des Repos halten.

- `recipe.json` - das verwendete Rezept; `recipe.py <out.json>` erzeugt es neu (Quelldatei(en), Schnitt, Tonhoehe, Schichten, Zielpegel)
- `aud.py build <recipe.json> <quellordner> <assets/audio>` - dekodiert, schneidet Stille, mischt Schichten,
  pegelt auf den Spitzenwert der Synthese des jeweiligen Klangs, schreibt mono 48 kHz 16 bit
- `lic.py <recipe.json>` - erzeugt die Tabellenzeilen fuer `assets/audio/LICENSES.md`
- `decode.py <quelle> <ziel>` - wandelt ogg/mp3/wav/flac per libsndfile (WSL) in Float-WAV (Ziel muss neu sein)
- `rework.py <decodiert> <assets/audio> <rows.json>` - numpy/scipy: legendaere Klaenge, Metallschritte, amb_clank, Schleifen
  und dritte Varianten (`python -I`; die Quellen liegen als OpenGameArt-Downloads ausserhalb des Repos)
- `remaster.py <quellordner> <ziel> <rows.json> [namen ...]` - numpy/scipy/soundfile: das heutige Rezept der meisten Klaenge samt
  Schleifen (geschichtet, auf Lautheit gepegelt, mindestens drei Varianten); mit Namen (`coins loop_rain`) nur diese. Die alten
  Rezepte in `rework.py` fuer `loop_world`, `loop_city` und `loop_undercity` sind damit abgeloest
- `music.py` - bereitet die Musikstuecke in `assets/music` auf
