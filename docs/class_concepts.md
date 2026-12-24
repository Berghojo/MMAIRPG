# Class concepts: four roles, five abilities each

Design document for the playable classes. The storyboards of all abilities are
`docs/concept/faehigkeiten_{bollwerk,feldscher,klinge,schuetze}.png`; every number lives in `game/sim/classes.cpp`.
Ability names and hints are German UI strings (ASCII transliteration).

## Ground rules

- **Left click is the basic attack** of the class. Keys **1-5** are the abilities. No target is ever needed.
- **Every ability moves the body.** The real position and the collision body travel, never only the mesh. A `MotionDef`
  gives mode, distance, start, end and a trapezoid speed curve; `advanceAbility` (`ability_run.cpp`) integrates it in
  slices of 1/120 s, so distance and effect time do not depend on the frame rate. The path ends at walls, closed doors,
  steep ground and deep water, and in front of enemies unless the motion goes through bodies.
- **Direction:** lunges, charges and leaps follow the aim (or the soft target), strafes and dashes the movement keys,
  retreats go away from the aim, the Lebenslinie is steered while it runs.
- **Four phases:** Ausholen, Bewegung, Wirkung, Erholung. Everything that happens hangs on an `AbilityMarker` (time, cue,
  picture, scale, camera shake): steps, shots, strikes, heals, zones, sounds and effects share one timeline.
- **Cancel rules** (`CancelRules`): from when a dodge, the next ability or walking may take over. Dodging before the
  first effect refunds the cooldown and the Aether. Stuns and heavy blows (18 % of the health) break interruptible wind-ups.
- **Aether** (100, +6 per second) pays for everything but the fillers; a filler that reaches someone returns some.
- **Same path for bots and the network.** Bots fill the same `Intent`. `combat_net.*` holds the authoritative server, the
  predicting client and a simulated link (latency, jitter, loss); it has no socket transport yet, the game runs the
  simulation in process.
- **Look at them:** `--studio --bildfolge --showcase <0..7> --camera 0,10,20` shows all five abilities of a figure in the
  four phases, `--faehigkeit <1..5>[,sec]` freezes one, `--faehigkeiten-debug` draws path, body, reach and markers live.

## Aim assist (generous, never wonky)

`WorldSim::aimAssist`: an enemy counts as aimed at when it stands in front of the caster and at most
`1 m x scale + 10 % of the distance` beside the aim line, and never more than 0.45 rad (26 degrees) off it. Up close
that forgives a sloppy swing, far away only a slightly-off shot. When it finds one, shots, throws and dashes bend
onto it; when it finds nothing they go exactly where the player aimed, so nothing ever fires at an enemy the player
is not pointing at. The Aetherinfusion (`Targeting::SoftAlly`) looks for party members instead and prefers the hurt ones. Party
projectiles get an extra 0.3 m of hit radius (`PROJECTILE_HIT_MARGIN`). The HUD crosshair turns red while the
assist has an enemy, and the target frame shows that enemy.

**Lock-on:** holding the right mouse button locks onto the enemy nearest the crosshair (within 40 m and 0.6 rad);
the camera turns to keep it in view and every attack and skill goes to it. Releasing the button returns to the free
camera.

**Control:** stuns interrupt wind-ups (the telegraph vanishes, "UNTERBROCHEN"). Bosses are immune to all control;
Kesselkolosse (brutes) can be stunned and interrupted but are too heavy to be pushed or pulled.

---

## Bollwerk - the boiler knight (tank, "Verteidiger")

**Fantasy.** A walking boiler in riveted plate with a tower shield and a heavy sabre. Everything about him is
weight and pressure: short, heavy steps, a steam charge, a leaping slam (all he does counts triple threat).

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD | Aether |
|---|---|---|---|---|---|---|
| 1 | Kolbenschlag (`piston_strike`) | hammer lunge, taunt | 1.5 m | Ausfall 1,5 m, Hammerschlag 2,8 m, verspottet | 1.5 s | +10 |
| 2 | Eiserne Bastion (`iron_bastion`) | shielded advance | 2 m | Vormarsch 2 m: 45 % Schutz 5 s, Spott, 30 Schild | 12 s | -20 |
| 3 | Dampfansturm (`steam_charge`) | ram through everything | 6 m | Ansturm 6 m: rammt alles im Weg, unterbricht | 9 s | -20 |
| 4 | Bebenhammer (`seismic_hammer`) | leaping slam | 2.5 m | Sprung 2,5 m: 30 im Umkreis 4 m, betaeubt 1,5 s | 15 s | -30 |
| 5 | Festungsprotokoll (`fortress_protocol`) | advance, aura for the group | 2 m | 2 m vor: Aura 7 m, 35 % Schutz, 45 Schild, 10 s | 75 s | -40 |

## Feldscher - the field surgeon (healer, "Heiler")

**Fantasy.** A battlefield medic with a lantern staff who heals on the move: steps, strafes and hops that end where
the group needs the light.

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD | Aether |
|---|---|---|---|---|---|---|
| 1 | Laternenpuls (`lantern_pulse`) | step and heal around | 1 m | 1 m vor: heilt 22 im Umkreis 9 m, blendet Gegner | 2 s | +8 |
| 2 | Aetherinfusion (`aether_infusion`) | side step, single heal | 1.5 m | Seitschritt 1,5 m: Ziel +50, dann 7 je s fuer 5 s | 8 s | -20 |
| 3 | Genesungsbake (`restoration_beacon`) | advance, healing lantern | 2 m | 2 m vor: Laterne heilt 9 je s im Umkreis 7 m, 10 s | 20 s | -30 |
| 4 | Notfallbarriere (`emergency_ward`) | retreat, dome that follows | 2.5 m | 2,5 m zurueck: 45 Schild, 35 % Schutz im Umkreis 5 m | 15 s | -25 |
| 5 | Lebenslinie (`lifeline_protocol`) | steerable walking channel, revives | 4 m | 4 m im Gehen: 5 x 20 im Umkreis 12 m, holt Gefallene | 90 s | -40 |

## Klinge - the alley butcher (melee damage, "Nahkampf")

**Fantasy.** A duellist who never stands still: crosses diagonally, blinks through the enemy, spins on, sidesteps the
answer.

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD | Aether |
|---|---|---|---|---|---|---|
| 1 | Zwillingsbogen (`twin_arc`) | diagonal cross step | 2 m | Diagonal 2 m: zwei Schnitte zu 12, Blutung 3 s | 1 s | +8 |
| 2 | Schattenschritt (`shadowstep`) | teleport | 5 m | Sprung durch die Schatten 5 m, trifft den ganzen Weg | 7 s | -20 |
| 3 | Wirbelsturm (`whirlwind`) | travelling spin | 3 m | Wandernder Wirbel 3 m: vier Treffer zu 9 rundum | 10 s | -25 |
| 4 | Phantomwacht (`phantom_guard`) | guarded evasive step, counter | 1.5 m | Ausweichschritt 1,5 m: 80 % Schutz 1 s, Konterhieb | 8 s | -15 |
| 5 | Finsternistanz (`eclipse_dance`) | arcing combo, execute | 4 m | Bogen 4 m: fuenf Hiebe, Finale; stark unter 35 % | 60 s | -40 |

## Schuetze - the steam-rifle marksman (ranged damage, "Fernkampf")

**Fantasy.** A gunslinger in a long duster who shoots while strafing, leaves devices behind and slips out of reach.

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD | Aether |
|---|---|---|---|---|---|---|
| 1 | Aetherpuls (`aether_pulse`) | side step, projectile | 1.2 m | Seitschritt 1,2 m, Aethergeschoss 30 m: 24 Schaden | 1 s | +8 |
| 2 | Uhrwerkdrohne (`clockwork_drone`) | advance, drone | 1.5 m | 1,5 m vor: Drohne schiesst 12 s auf Gegner, 18 m | 18 s | -25 |
| 3 | Sogschritt (`slipstream_step`) | dash, untouchable | 5 m | Sprint 5 m in Laufrichtung, unberuehrbar | 7 s | -15 |
| 4 | Druckfeld (`concussive_field`) | retreat, field at the start | 2 m | 2 m zurueck: Feld 3,5 m, betaeubt und bremst 5 s | 12 s | -20 |
| 5 | Ueberdrucksalve (`overclock_barrage`) | strafe, eight bolts | 3 m | Seitlauf 3 m: acht durchschlagende Bolzen zu 20 | 60 s | -40 |

## Bots

The first rule that fits, per role (`WorldSim::botIntent`):
- **Bollwerk:** a wind-up -> Bebenhammer, else Dampfansturm; two allies low or himself under 30 % -> Festungsprotokoll;
  a gap -> Dampfansturm; a loose enemy or under pressure -> Eiserne Bastion; a pack -> Bebenhammer; else Kolbenschlag.
- **Feldscher:** a fallen ally or a group in danger -> Lebenslinie; one under 45 % -> Aetherinfusion; pressed or an ally
  close by under 40 % -> Notfallbarriere; two hurt -> Genesungsbake; the rest and nothing to heal -> Laternenpuls.
- **Klinge:** a wind-up or being chased -> Phantomwacht; a gap -> Schattenschritt; boss, brute or pack -> Finsternistanz,
  then Wirbelsturm; else Zwillingsbogen.
- **Schuetze:** an enemy too close -> Druckfeld, then Sogschritt; boss, brute or pack -> Ueberdrucksalve; in range ->
  Uhrwerkdrohne; else Aetherpuls.
