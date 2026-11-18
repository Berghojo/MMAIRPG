# Schriften (assets/fonts)

Schriften der Benutzeroberflaeche. `engine/gfx/font_atlas.cpp` liest sie beim Start und backt ihre
Glyphen in einen Distanzfeld-Atlas (eine Textur fuer alle Groessen, Konturen und Schatten). Fehlt
eine Datei, wird fuer diese Schriftrolle die eingebaute 5x7-Pixelschrift verwendet.

## Regeln

- Nur Schriften unter **SIL Open Font License 1.1** oder freier (CC0 / Public Domain). Die Lizenz-
  datei liegt daneben, unten steht eine Zeile mit Quelle und Lizenz.
- Unveraendert einchecken (die OFL erlaubt Umbenennen nur ohne den reservierten Namen zu aendern;
  wir benennen nur die Datei, nicht die Schrift).
- Downloads sind fremde Daten: in ein frisches Verzeichnis, nichts daraus ausfuehren.

## Rollen

| Rolle (`mm::FontFace`) | Datei | Verwendung |
|------------------------|-------|------------|
| Body    | `BarlowSemiCondensed-Medium.ttf` | Fliesstext, Hinweise, Zahlen in Leisten |
| Bold    | `BarlowSemiCondensed-Bold.ttf`   | Beschriftungen, Schadenszahlen, Tasten |
| Display | `Cinzel.ttf`                     | Titel, Boss- und Gebietsnamen, Banner |

## Dateien

| Datei | Quelle | Autor | Lizenz |
|-------|--------|-------|--------|
| `Cinzel.ttf` (variabel, Standardinstanz Regular) | https://github.com/google/fonts/tree/main/ofl/cinzel (`Cinzel[wght].ttf`) | The Cinzel Project Authors (Natanael Gama) | OFL 1.1, `OFL-Cinzel.txt` |
| `BarlowSemiCondensed-Medium.ttf` | https://github.com/google/fonts/tree/main/ofl/barlowsemicondensed | The Barlow Project Authors (Jeremy Tribby) | OFL 1.1, `OFL-Barlow.txt` |
| `BarlowSemiCondensed-Bold.ttf` | https://github.com/google/fonts/tree/main/ofl/barlowsemicondensed | The Barlow Project Authors (Jeremy Tribby) | OFL 1.1, `OFL-Barlow.txt` |
