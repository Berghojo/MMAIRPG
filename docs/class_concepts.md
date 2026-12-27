# Class concepts: five classes, five abilities each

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
  first effect refunds the cooldown. Stuns and heavy blows (18 % of the health) break interruptible wind-ups.
- **Cooldowns** are the only limit on abilities; there is no mana.
- **Same path for bots and the network.** Bots fill the same `Intent`. `combat_net.*` holds the authoritative server, the
  predicting client and a simulated link (latency, jitter, loss); it has no socket transport yet, the game runs the
  simulation in process.
- **Look at them:** `--studio --bildfolge --showcase <0..9> --camera 0,10,20` shows all five abilities of a figure in the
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
He builds pressure (`breath`, shown as "Druck") with abilities 1 to 4 and by blocking, and the fortress spends it. Thrown bodies crash into walls
and each other (`slam`), and the held bastion stores what it blocks (`store`). The ranks of his three paths are listed in README.md ("Pfade des Bollwerks").

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD |
|---|---|---|---|---|---|
| 1 | Kolbenschlag (`piston_strike`) | hammer lunge, taunt | 2 m | Schwerer Hammerschlag: verspottet, gibt 1 Druck | 4.5 s |
| 2 | Eiserne Bastion (`iron_bastion`) | held guard that stores blocked damage | 2 m | Halten: Schild hoch. Loslassen: Druckwelle | 12 s |
| 3 | Dampfansturm (`steam_charge`) | ram through everything | 7 m | Ansturm: rammt Gegner und wirft sie um | 10 s |
| 4 | Bebenhammer (`seismic_hammer`) | leaping slam | 4 m | Sprung: Beben betaeubt und bremst Gegner | 14 s |
| 5 | Festungsprotokoll (`fortress_protocol`) | advance, aura for the group | 2 m | Aura: schuetzt alle, verbraucht den Druck | 30 s |

## Feldscher - the field surgeon (healer, "Heiler")

**Fantasy.** A battlefield medic with a lantern staff who heals on the move: steps, strafes and hops that end where
the group needs the light.

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD |
|---|---|---|---|---|---|
| 1 | Laternenpuls (`lantern_pulse`) | step and heal around | 1 m | 1 m vor: heilt 22 im Umkreis 9 m, blendet Gegner | 2 s |
| 2 | Aetherinfusion (`aether_infusion`) | side step, single heal | 1.5 m | Seitschritt 1,5 m: Ziel +50, dann 7 je s fuer 5 s | 8 s |
| 3 | Genesungsbake (`restoration_beacon`) | advance, healing lantern | 2 m | 2 m vor: Laterne heilt 9 je s im Umkreis 7 m, 10 s | 20 s |
| 4 | Notfallbarriere (`emergency_ward`) | retreat, dome that follows | 2.5 m | 2,5 m zurueck: 45 Schild, 35 % Schutz im Umkreis 5 m | 15 s |
| 5 | Lebenslinie (`lifeline_protocol`) | steerable walking channel, revives | 4 m | 4 m im Gehen: 5 x 20 im Umkreis 12 m, holt Gefallene | 90 s |

**Paths.** The same three run through every ability:

- **Blood (Blutpfad):** heals by hurting. Drains life to the most wounded, opens wounds and tears them all at once, pays with the healer's own life, binds the group so it shares its blows.
- **Holy (Lichtpfad):** prevents. A guardian angel catches a deadly blow, hallowed ground cleanses, beams of light strike enemies and mend allies, blinded enemies hit softer, surplus healing becomes a shield.
- **Technology (Technikpfad):** works on its own. Nanites hop from the healthy to the wounded, coils arc between each other, medic drones look for patients, overclocking makes the group's abilities recharge faster.

## Klinge - the alley butcher (melee damage, "Nahkampf")

**Fantasy.** A duellist who never stands still: crosses diagonally, blinks through the enemy, spins on, sidesteps the
answer.

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD |
|---|---|---|---|---|---|
| 1 | Zwillingsbogen (`twin_arc`) | diagonal cross step, two notches | 2 m | Zwei Schnitte mit je 15 Schaden und je 1 Kerbe | 3 s |
| 2 | Schattenschritt (`shadowstep`) | teleport behind the target | 5 m | Sprung hinter das Ziel, 18 Schaden und 1 Kerbe | 8 s |
| 3 | Wirbelsturm (`whirlwind`) | spin while walking freely | free | Wirbel im Laufen: 5-mal 8 Schaden und 1 Kerbe | 10 s |
| 4 | Phantomwacht (`phantom_guard`) | evasive step into a parry, answer from behind the attacker | 1.5 m | 1,2 s Parade: hinter den Angreifer, 26 Schaden | 8 s |
| 5 | Finsternistanz (`eclipse_dance`) | leaps from enemy to enemy, reaps the notches, execute | free | 8 Spruenge zu Gegnern, dann die Kerbenernte | 24 s |

Notches (`fx.notches`) tie the kit together: the fifth tears a body open. The three paths of every web are lightning (`storm`), poison (`venom`) and steam (`steam`), see README.

## Schuetze - the steam-rifle marksman (ranged damage, "Fernkampf")

**Fantasy.** A gunslinger in a long duster who shoots while strafing, leaves devices behind and slips out of reach.

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD |
|---|---|---|---|---|---|
| 1 | Aetherpuls (`aether_pulse`) | side step, charged projectile | 1.2 m | Halten laedt auf: 24 bis 72 Schaden, stoppt beim ersten Gegner | 2.5 s |
| 2 | Springmine (`powder_mine`) | advance, mine | 0.6 m | Mine mit 48 Schaden im Umkreis von 3,5 m, 3 Aufladungen | 8 s |
| 3 | Donnerbuechse (`scatter_shot`) | cone, thrown back | 4 m | Schrotkegel 9 m: nah 72 Schaden, am Rand 14 | 7 s |
| 4 | Enterhaken (`grapple_hook`) | pulled along a rope | 22 m | zieht zu Gegnern, an Waende und auf Daecher, 22 Schaden | 9 s |
| 5 | Luftschlag (`air_strike`) | stands, bombs on the target | 0 m | zwoelf Bomben zu je 38 in einer Reihe | 60 s |

**Paths.** No rank replaces anything, so all three can be combined freely: Elektrizitaet is what happens to the enemy that is hit,
Schwarzpulver is what happens at the place, Technologie is who else takes part.

| Ability | Elektrizitaet 1 / 2 / 3 | Schwarzpulver 1 / 2 / 3 | Technologie 1 / 2 / 3 |
|---|---|---|---|
| Aetherpuls | lightning jumps from the enemy hit to others nearby / the shot flies through enemies / the chained enemies rush at each other | explodes / whoever is hit glows and blows up, hurling the others / a full charge bounces on | two drones are always there and fire pulses of their own in a fight / the shot looks for its own way through enemies / held on: hero and drones pour out a beam |
| Springmine | stuns, lightning chains to nearby enemies / your other mines pass the lightning on, longer and stronger / lightning charges you and allies: crit chance, crit damage, faster attacks | bigger, throws bodies up / breaks into four small mines / each further blast is stronger, every mine leaves fire | a crawling drone walks along and keeps laying small mines / every mine grows legs and runs to enemies / shoots until it blows |
| Donnerbuechse | stuns and current jumps on / hold to bundle the shot: less spread, up to twice the damage (`charge.spread`) / two charges with a short pause (`between`) and a longer cooldown | whoever takes most of the shot blows up at once / looking steeply down: rocket jump, blast and fire below / bodies fly and blow up when they hit a body or a wall | goes through bodies: whoever stands behind takes full damage instead of 30 % / every pellet becomes a small drone that hunts through several enemies / drones shield the way back |
| Enterhaken | a winch keeps the rope taut for 10 s, the party rides it both ways with the jump key, 4 s pause per hero / whoever rides is charged (crits, attack tempo, running speed) / lightning-fast ride, the arrival stuns around it | light enemies come to the hero / runs through a whole line and brings all of them / blast on arrival that throws them back | aimed upwards, a drone holds the hook in the open air, up to 12 m high, and with the winch the whole party rides up there; the hands stay free: abilities work on the rope, and a body hangs below the drone for up to 4 s (`dangles`), the jump key lets go / where the hero arrives a drone stays and keeps hooking enemies to itself, with the effects of the other paths / drones close a cage around the arrival: light enemies cannot leave and bounce off the bars, heavy ones take 30 % more damage |
| Luftschlag | the target area is charged for 10 s, every blow of the party from inside leaps on / its edge is a fence of lightning that stuns whoever crosses it / a second press draws field and enemies together, then the thunder falls, stronger the more time was left | held: one giant bomb instead of the row / five duds stay, any shot or blast sets them off / a gigantic last bomb | a drone circles above and calls small airstrikes on its own, with every effect of the bombs / a golem lands and fights for 20 s / the golem inherits the other paths |

Bosses and heavy bodies are never pulled or hurled: they take the damage of the impact at once, and the hook pulls the hero to them.

## Ronin - the aether samurai (ranged damage, "Fernkampf")

**Fantasy.** A precise duellist with one great katana: slow wind-ups, sweeping aether arcs, a stance that answers the blow.

**Look.** The Sichelkessel set: indigo lacquered lamellae with brass edges over a cream robe, a rust-red sash, tied shin guards, an open helm
with a brass half moon, an aether tank and the scabbard on the back. It is medium armour, so the Schuetze can wear it too.

**Blade waves.** Every cut hits up close and also sends a crescent of aether on (basic attack 13 m, abilities 11 to 15 m, 80 % of the cut's damage). It passes
through everyone in its way and never strikes a body the blade has already hit.

**Breath** (0 to 3): abilities 1 to 4 give one point when they are completed, a parry in the Eisenruhe one more. The Himmelsiegel spends all of it, 12 % more
damage on its own cuts per point.

| Key | Ability | Movement and purpose | Way | Effect (UI hint) | CD |
|---|---|---|---|---|---|
| 1 | Sichelschlag (`ronin_great_arc`) | held key charges while walking (`charge`), letting go lunges and sends a blade whose size and damage grow with the charge | 3 m | Halten laedt auf: groessere Klinge, mehr Schaden | 8 s |
| 2 | Susanoo (`ronin_steam_moon`) | spirit armour (`armor`, `AbilityCue::Armor`), cast while walking | 0 m | 6 s: 45 Schild, 30 % schneller, Ausweichen laedt 150 % schneller | 14 s |
| 3 | Eisenruhe (`ronin_iron_stance`) | parry stance he can walk in: undoes one attack completely (`parries`), answers with a shockwave that hurts, then ends | free | Pariert einen Angriff ganz, Druckwelle trifft alle | 12 s |
| 4 | Wolkenpfad (`ronin_cloud_path`) | dash slash through bodies, cuts everyone on the way | 8 m | 8 m Sturmschnitt: 24 Schaden an allen im Weg | 8 s |
| 5 | Himmelsiegel (`ronin_sky_seal`) | leap, then a flurry of huge cuts from the air | 3 m | Sprung in die Luft: 10 Hiebe zu 5, Schlusshieb zu 15 | 24 s |

The stance has no way of its own (`stanceWalk`: the player walks). `hang` keeps a leap at its top for a share of the way.

**Paths.** The base kit throws nobody back. Every web has the same three: steam (`flow`: knockback, thrust, speed, changes of direction), heat (`ember`: burning, auras, fire left
on the ground, explosions) and cold (`oath`: shields, guard and healing for allies, slows, frozen ground, ice barriers). The bridges join two of them.
The steam ranks are listed in README.md ("Pfade des Ronin").

## Bots

The first rule that fits, per role (`WorldSim::botIntent`):
- **Bollwerk:** a wind-up -> Bebenhammer, else Dampfansturm; two allies low, himself under 30 % or a pack with full pressure -> Festungsprotokoll;
  a gap -> Dampfansturm; a loose enemy or under pressure -> Eiserne Bastion; a pack -> Bebenhammer; else Kolbenschlag.
- **Feldscher:** a fallen ally or a group in danger -> Lebenslinie; one under 45 % -> Aetherinfusion; pressed or an ally
  close by under 40 % -> Notfallbarriere; two hurt -> Genesungsbake; the rest and nothing to heal -> Laternenpuls.
- **Klinge:** a wind-up or being chased -> Phantomwacht; a gap -> Schattenschritt; boss, brute or pack -> Finsternistanz,
  then Wirbelsturm; else Zwillingsbogen.
- **Schuetze:** an enemy too close -> Donnerbuechse; boss, brute or pack -> Luftschlag; chased -> Springmine; a lone, badly
  wounded enemy far away -> Enterhaken; else Aetherpuls, charged to 70 %.
- **Ronin:** keeps 6 to 8 m away; chased up close -> Eisenruhe; out of reach -> Wolkenpfad; boss, brute or pack -> Himmelsiegel; two or more, a strong foe or chased, without a shield -> Susanoo; someone near on the way -> Wolkenpfad;
  else Sichelschlag.
