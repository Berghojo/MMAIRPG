# Animation: Schwaechen beheben und Bewegungen automatisch erzeugen

Stand 2026-11-25. Die Animation ist vollstaendig prozedural (`game/sim/character.cpp`, `anim_layers.cpp`,
`skill_anim.cpp`, `npc_anim.cpp`): Gang aus derselben Schrittformel wie die Sim (kein Rutschen), Bein-IK, Federn,
Schwung-Neigung, Arten-Stile, Idle-Schicht, Schlaege und 32 Faehigkeiten als handgeschriebene Kurven. Verglichen mit
Spielen mit dynamischer Animation (Overgrowth, Euphoria in GTA IV/RDR2, Motion Matching in The Last of Us Part II /
For Honor) fehlen drei Dinge: physikalische Reaktionen, natuerliche Uebergaenge (Anfahren, Anhalten, Wenden) und
eine Quelle fuer Bewegungen, die nicht von Hand in Code getippt werden muessen.

## Teil 1: Laufzeit (Schwaechen)

Alles bleibt in `game/sim` (deterministisch, ohne GL, ohne Heap pro Bild, getestet).

| # | Schwaeche | Loesung | Bekannt aus |
|---|-----------|---------|-------------|
| R0 | Bewegung nie im Ablauf gesehen | `--filmstreifen`: rendert eine geskriptete Aktionsfolge headless als Bildfolge + Kontaktbogen | - |
| R1 | Harte Wechsel zwischen Aktionen, Federn verschmieren | **Inertialisierung**: beim Aktionswechsel Pose-Versatz und -Geschwindigkeit merken und mit einem Polynom 5. Grades in ~0.2 s abbauen (statt Ueberblenden) | Gears of War (Bollo, GDC 2018) |
| R2 | Kein Anfahr-, Anhalte- oder Wendeschritt | Geschwindigkeitswechsel erkennen: Anhalteschritt (letzter Fuss stellt sich neben den Standfuss), Wenden ueber einen Standfuss (Pivot) bei > ~100 Grad, Anfahrschritt mit Gewichtsverlagerung | Motion-Matching-Daten, hier als Regeln |
| R3 | Treffer biegen nur eine Pose | **Reaktionsschicht**: Oberkoerper (Becken, Wirbel, Brust, Kopf, Arme) als gedaempfte Drehfedern, Treffer geben einen Impuls nach Richtung und Wucht | Overgrowth |
| R4 | Kein Stolpern | **Balance ueber den Capture Point** (inverses Pendel: `x_cp = x_com + v_com / omega`, `omega = sqrt(g / h)`): liegt er ausserhalb der Standflaeche, setzt die Figur einen Ausfallschritt dorthin | Euphoria-artige Balance |
| R5 | Tod ist ein festes Fallen | **Ragdoll**: Verlet-Punkte auf den Gelenken, Laengen- und Winkelgrenzen, Bodenkontakt gegen `Ground`, startet aus der animierten Pose mit dem Impuls des letzten Treffers | GTA IV, Overgrowth |

Reihenfolge: R0 zuerst (ohne Filmstreifen ist nichts davon beurteilbar), dann R1, R2, R3/R4, R5.
Pruefgroessen (Tests): Fussrutschen in cm bei geplanten Fuessen, Bodendurchdringung, Zeit mit dem Schwerpunkt
ausserhalb der Standflaeche, Ruck (dritte Ableitung) an Aktionswechseln, Determinismus.

## Teil 2: Bewegungen automatisch erzeugen (`mm_motionbake`)

Ziel: Faehigkeiten, Idles, Emotes und Interaktionen (Sitzen in den neuen Hausinnenraeumen) entstehen als Daten, die
ein Offline-Werkzeug erzeugt, nicht als Code. Die Laufzeit bleibt prozedural: gebackene Kurven fahren dieselben
Parameter wie heute (`SkillPose`: Wirbel, Arme, Becken, Fuesse, Huepfen, Drehung), IK, Federn, Reaktionen und
Arten-Stile liegen weiter darueber. So bleiben gebackene Bewegungen deterministisch, billig und auf alle Arten,
Koerper und Waffen uebertragbar.

```
 Quelle A: Bewegungsdaten (BVH)      Quelle B: Bewegungsbeschreibung (JSON)
            |                                   |
     Einlesen + Umzielen                Raum-Zeit-Optimierung
 (Gelenkzuordnung, Skalierung,        (Ziele, Kontakte, Balance,
  Wurzelbewegung, Fusskontakte)         Gelenkgrenzen, Aufwand, Ruck)
            \                                   /
             +--------> Einpassen in die Laufzeitparameter
                         (Gauss-Newton auf Gelenkpositionen mit der echten FK des Animators)
                                      |
                           Stilpaesse (automatisch)
               (Ausholen vor dem Ausloesen, Nachschwingen, Zeitverzerrung
                auf den Ausloesemoment der Sim, Arten-Stil)
                                      |
                         Schluesselreduktion -> Key{t, v, ease}
                                      |
              Pruefen: Messgroessen + Filmstreifen + Tests -> eingecheckte Daten
                    (assets/motions/*.mmo, Laufzeit liest Tabellen)
```

### Quellen
- **A: Motion-Capture mit freier Lizenz.** Die CMU Graphics Lab Motion Capture Database ist fuer jede Nutzung frei;
  es gibt BVH-Umwandlungen. Wie bei Texturen: Manifest mit gepinnten sha256, Download ausserhalb des Repos, Python mit
  `-I`, Daten gelten als nicht vertrauenswuerdig. Nicht verwenden: AMASS, HumanML3D und daraus trainierte
  Text-zu-Bewegung-Modelle (nur nicht-kommerziell), Mixamo (Weitergabe der Daten nicht erlaubt).
- **B: Synthese ohne Daten.** Eine Bewegung wird beschrieben statt gespielt: Dauer, Kontaktphasen je Fuss,
  Zielpunkte fuer Haende/Waffe zu Zeitpunkten (z. B. Klinge trifft bei `castTime` 1.2 m vor der Brust), Stil
  (schwer/leicht/schnell). Der Optimierer sucht die Schluesselwerte (~30 Parameter x ~8 Schluessel), die die Ziele
  treffen und dabei Aufwand und Ruck minimieren, den Schwerpunkt ueber der Standflaeche halten und Gelenkgrenzen
  einhalten (Raum-Zeit-Bedingungen, Witkin/Kass 1988). Klein genug fuer ein eigenes L-BFGS in `mm_core`, ohne
  Fremdbibliothek, deterministisch.

### Einpassen statt Abspielen
Retargeting liefert Gelenkpositionen am Koerper des Spiels. Statt Gelenkrotationen abzuspielen, sucht der Einpasser
pro Bild die Laufzeitparameter, deren Auswertung durch den echten `HumanoidAnimator` den Positionen am naechsten kommt
(Haende, Ellbogen, Fuesse, Kopf, Becken). Damit sieht das Spiel genau das, was der Einpasser misst; Restfehler sind
eine Kennzahl. Fehlen Freiheitsgrade (z. B. Handgelenk), meldet der Fehler das, und `SkillPose` waechst gezielt.
Fuer den Gang werden statt Schluesseln phasenabhaengige Kurven (wenige Fourier-Koeffizienten je Kanal und
Geschwindigkeitsband) eingepasst, die die handgetunten Gangkonstanten ersetzen.

### Stilpaesse
- **Zeitverzerrung:** die Spitze der Hand-/Waffengeschwindigkeit wird auf den Ausloesemoment der Faehigkeit gelegt,
  Dauer auf `animTime`; Spiel-Timing gewinnt immer gegen die Aufnahme.
- **Ausholen und Nachschwingen** (Animationsprinzipien): kurze Gegenbewegung vor der Hauptbewegung, wenn die
  Aufnahme keine hat; Nachschwingen uebernehmen die Laufzeitfedern.
- **Arten-Stil:** Automaten quantisiert und ruckartig, Rattenvolk gebueckt und schneller, wie heute in `speciesStyle`.

### Pruefen und Backen
Messgroessen wie in Teil 1 plus Einpassfehler; Schwellen brechen das Backen ab. Jede gebackene Bewegung bekommt
einen Filmstreifen-Bogen zur Sichtpruefung. Die Daten sind eingecheckt (klein: wenige KB je Bewegung), die Laufzeit
liest sie ohne Allokation pro Bild; Tests pruefen Laden, Grenzen, Determinismus und Gleichheit zum Code-Pfad, solange
beide existieren.

### Ausbaustufen
1. Messgroessen + Filmstreifen (gemeinsam mit Teil 1, R0).
2. BVH-Einlesen, Umzielen, Fusskontakte; Einpassen in `SkillPose`; Datenformat + Laufzeitleser; Pilot: eine
   Faehigkeit aus Daten statt aus Code, Ergebnis gegen die Handversion vergleichen.
3. Synthese aus Beschreibungen (Quelle B) fuer die restlichen Faehigkeiten.
4. Gangkurven aus Aufnahmen; Idles, Emotes, Sitzen/Benutzen fuer Innenraeume und Stadtbewohner.
5. Spaeter: Motion Matching ueber den gebackenen Bestand, falls Uebergaenge mit Regeln (R1/R2) nicht reichen.
