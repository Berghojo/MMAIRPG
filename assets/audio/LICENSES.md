# Aufnahmen (assets/audio)

Optionale Tonaufnahmen, die die prozedurale Synthese einzelner Klaenge ersetzen
(`buildSoundBank`, engine/audio/sounds.cpp). Fehlt eine Datei, wird der Klang wie
bisher synthetisiert - Tests und Headless-Laeufe brauchen diesen Ordner nicht.

## Regeln

- Nur **CC0 / Public Domain**. Jede Datei bekommt unten eine Zeile mit Quelle (URL),
  Autor und Lizenz.
- Format: WAV, mono, 48 kHz, 16 bit (der Lader nimmt auch 24 bit/float, Stereo und
  andere Raten und wandelt um, aber eingecheckt wird mono 48 kHz 16 bit).
- Name: `<sfxName>_<n>.wav`, n = 0, 1, 2 ... ohne Luecke, hoechstens 8
  (`MAX_RECORDED_VARIATIONS`); `sfxName` steht in engine/audio/sounds.cpp
  (z. B. `hit_metal_0.wav`). Mindestens 3 Varianten pro Klang.
- Schleifen (`loop_*`) bleiben synthetisch, damit sie nahtlos sind; Dateien dafuer
  werden ignoriert.
- Downloads sind fremde Daten: in ein frisches Verzeichnis, Python nur mit `-I`,
  nichts daraus ausfuehren. Pegel vor dem Einchecken auf etwa -1 dBFS Spitze bringen
  und Stille am Anfang abschneiden (der Klang muss sofort einsetzen).

## Dateien

| Datei | Quelle | Autor | Lizenz |
|-------|--------|-------|--------|
| (noch keine) | | | |
