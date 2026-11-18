# Class concepts: four roles, eight abilities each

Design document for the playable classes. Read with the concept art
(`docs/concept/classes_all.png`, `classes_bollwerk_feldscher_klinge.png`); the numbers live in
`game/sim/classes.cpp`, the rules in `game/sim/skills.cpp`. Skill names and hints are German UI strings
(ASCII transliteration); the English glosses here are for design discussion only.

## Ground rules (unchanged, all eight slots follow them)

- **No resource.** The cooldown is the only gate. Fillers are short (under 10 s), control and burst
  are 12-30 s, the big party cooldowns (group mitigation, revive) are 40-60 s, so they are decisions.
- **Charges.** Eight skills store 2-3 uses (`SkillDef::charges`). Each spent charge regrows on its own
  timer (`recharge`, one at a time, independent of the cooldown); `cooldown` is then only a short lockout
  (0.8-2 s) between two uses. Charges go to the skills whose fantasy is "a pouch of" something or a
  burst of mobility: Kolbenramme and Schleppanker (2 / 12 s and 16 s), Heiltinktur (3 vials / 3 s),
  Wundsalbe (2 / 8 s), Hakensprung (2 / 10 s), Beilwurf (2 / 9 s), Druckgranate (2 / 16 s), Rueckstoss
  (2 / 9 s). They allow a double gap-close or a quick re-position, but sustained use is paced by the
  recharge, which matches the old cooldown. Rules (tested): 1-3 charges, recharge longer than the
  lockout and at most 60 s. Bots spend one charge and wait for it to regrow; they burn the reserve only
  in an emergency (Heiltinktur under 50 %, Rueckstoss with an enemy under 1.8 m).
- **Icons.** Every skill has a procedural icon (`game/content/skill_icons.*`, 2D signed distances,
  class-coloured ground, brass frame for 1-4 and copper for 5-8). `build-check/mm_icons --out x.png --flat`
  writes the atlas for review.
- **Fluid combat.** Everything is instant or cast on the move. A cast is never longer than 0.5 s;
  only two skills root the caster (the sniper shot and the revive), and both are short.
- **Smart targets.** Nobody clicks frames: enemy skills take the soft target in the aim direction,
  heals the ally with the lowest health, the revive the nearest fallen ally.
- **Same path for bots.** Every skill is reachable from an `Intent`; the bot brain uses all eight.
- **Keys 1-8.** Slots 1-4 are the original core kit, slots 5-8 the new abilities. The core kit is
  what a new player needs; 5-8 add the role's depth (control, group play, payoffs).

## The new mechanics they share

The new abilities are built from a few reusable rules instead of eight one-off scripts:

| Mechanic | What it does | Who uses it |
|---|---|---|
| **Interrupt** | cancels an enemy's wind-up: the telegraph on the ground vanishes ("UNTERBROCHEN") | Schottschlag, Blendlaterne, Knaufschlag, Prellschuss |
| **Stun** | the enemy stands still and does nothing for a moment | same four |
| **Slow** | the enemy moves at a fraction of its speed | Beilwurf |
| **Knock-back / pull** | the enemy is shoved away or dragged in | Prellschuss / Schleppanker |
| **Party aura** | a guard or heal hits every party member around the caster | Dampfwand, Lazarettglocke |
| **Heal over time** | heals once a second for a while | Wundsalbe |
| **Revive** | a fallen ally stands back up in combat | Riechsalz |
| **Payoff** | a skill that is stronger after another (bleed, low health) | Aderlass, Schlachterhieb |
| **Damage zone** | a ground circle that hurts enemies every half second | Sperrfeuer |
| **Threat drop** | sheds a share of the caster's threat on every enemy | Nebeltopf |

**Bosses are immune to control** (no stun, interrupt, slow, knock-back or pull): the Druckmeisterin's
telegraphs stay something to dodge, not something to switch off. Kesselkolosse (brutes) can be
interrupted and stunned, but are too heavy to be pushed or pulled. This makes interrupts a real job in
trash packs (the brute's cone slam) without trivialising the boss.

---

## Bollwerk - the boiler knight (tank, "Verteidiger")

**Fantasy.** A walking boiler in riveted plate: kettle helm with a glowing vision slit, a tower shield
with a gear emblem and a slot, a heavy sabre, a brass signal horn at the hip. Everything about him is
pressure: he builds it, holds it and vents it, and he plants himself between the party and harm.

**Role.** Hold every enemy's attention (all he does counts triple threat), put enemies where he
wants them, switch off dangerous wind-ups, and spend his armour on others when the group is in
trouble. He mitigates with the steam shield, not by blocking.

| Key | Skill | Gloss | Effect | CD |
|---|---|---|---|---|
| 1 | Kesselpfeife | boiler whistle | taunt: the target attacks only you for 4 s, you top its threat | 12 s |
| 2 | Dampfschild | steam shield | 50 % less damage and a 40 absorb for 5 s | 20 s |
| 3 | Kolbenramme | piston ram | 6 m charge, frontal hit, knocks small enemies back | 10 s |
| 4 | Ueberdruckventil | pressure valve | steam blast around you, quadruple threat | 6 s |
| 5 | **Schleppanker** | drag anchor | chained harpoon from the shield: drags an enemy up to 14 m to you, 10 damage, triple threat | 14 s |
| 6 | **Schottschlag** | bulkhead slam | shield edge to the face: 12 damage, interrupts and stuns 1.5 s | 16 s |
| 7 | **Dampfwand** | steam wall | every valve open: the party within 10 m takes 25 % less damage for 6 s | 40 s |
| 8 | **Eiserner Beistand** | iron succour | charges to the ally in the most danger, gives them a 45 absorb, every enemy within 5 m of the arrival turns on you for 3 s | 25 s |

*Play pattern.* Anchor the caster or the loose add to you, ram into the pack, vent for threat;
slam the brute's wind-up shut; drop the steam wall before the boss's ring; jump to the healer when
something gets through.

## Feldscher - the field surgeon (healer, "Heiler")

**Fantasy.** A medic of the steam city's barricades: a lantern staff burning with a medicinal flame,
goggles, a long coat with a red-cross armband, a satchel of tinctures and vials. She heals by
chemistry and light, her lantern frightens what comes too close, and as long as she stands nobody
stays down (the concept art's action panel: kneeling among the fallen in a ring of light).

**Role.** Triage: single heals, heals over time, group heals and an emergency button; in-combat
resurrection; one control skill to save herself; chip damage when the party is healthy (her staff's
Funkenglut heals as it hits).

| Key | Skill | Gloss | Effect | CD |
|---|---|---|---|---|
| 1 | Heiltinktur | healing tincture | heals the weakest ally 40 (0.3 s cast on the move) | 2.5 s |
| 2 | Heilnebel | healing mist | healing steam on the ground: 8 per second for 6 s | 18 s |
| 3 | Notventil | emergency valve | 70 heal and a 40 absorb at once | 45 s |
| 4 | Saeurephiole | acid vial | thrown vial | 1.2 s |
| 5 | **Wundsalbe** | wound salve | the weakest ally heals 9 per second for 8 s (pre-heal the tank) | 6 s |
| 6 | **Lazarettglocke** | field hospital bell | rings the lantern's bell: every party member within 14 m heals 30 | 24 s |
| 7 | **Blendlaterne** | blinding lantern | opens the shutter: enemies within 6 m are blinded (stunned 2 s), their wind-ups broken | 30 s |
| 8 | **Riechsalz** | smelling salts | the nearest fallen ally within 10 m gets back up with 40 % health (0.5 s, rooted) | 60 s |

*Play pattern.* Keep Wundsalbe rolling on the tank, tincture the spikes, bell when the boss's
eruptions hit everyone, flash the lantern when trash reaches her, salts the moment someone falls.

## Klinge - the alley butcher (melee damage, "Nahkampf")

**Fantasy.** An alley fighter with two serrated cleavers and a red scarf: fast, close and bloody. She
opens wounds and then makes them pay, she is never far from her target, and she finishes what is
weak. Her action panel is a red whirl in the middle of the enemy.

**Role.** The highest sustained melee damage, single-target burst through bleed payoffs and an
execute, plus the group utility a melee carries: an interrupt and a snare.

| Key | Skill | Gloss | Effect | CD |
|---|---|---|---|---|
| 1 | Hakensprung | hook leap | leaps up to 10 m to the enemy and hits it | 10 s |
| 2 | Kreiselhieb | whirl cut | hits everything within 3 m | 6 s |
| 3 | Saegezahn | saw tooth | cut that bleeds 7 per second for 6 s | 6 s |
| 4 | Ueberdruck | overpressure | +40 % damage for 6 s | 30 s |
| 5 | **Beilwurf** | cleaver throw | throws a cleaver 15 m: 14 damage, the enemy is slowed by half for 4 s | 8 s |
| 6 | **Knaufschlag** | pommel strike | 8 damage, interrupts and stuns 1 s | 14 s |
| 7 | **Aderlass** | bloodletting | rips the wound open: the bleed's remaining damage lands at once (x1.5) plus 10; heals you for half of it | 12 s |
| 8 | **Schlachterhieb** | butcher's chop | heavy double chop: 26 damage, x2.5 against an enemy under 35 % health | 9 s |

*Play pattern.* Saw tooth, combo, bloodletting while the bleed is fresh, saw tooth again; empower and
chop when the target drops under a third; pommel the brute's slam; a thrown cleaver catches anything
running for the healer.

## Schuetze - the steam-rifle marksman (ranged damage, "Fernkampf")

**Fantasy.** Wide hat, scarf over the face, a pressure tank on the back, a scoped steam rifle with a
glowing barrel. Precise at long range, explosive up close; he uses pressure for knock-back and
blasts (the action panel: a shot throws an enemy through the air, a blast behind it).

**Role.** Ranged sustained damage, area zones for packs, positional control (knock-back), and
self-reliance: disengage and shedding threat so the tank keeps the enemies.

| Key | Skill | Gloss | Effect | CD |
|---|---|---|---|---|
| 1 | Dampfbuechse | steam gun | aimed shot, 24 m | 0.8 s |
| 2 | Schrotfaecher | shot fan | five bullets in a fan, 12 m | 8 s |
| 3 | Druckgranate | pressure grenade | explodes after 0.9 s in a 3.5 m circle | 15 s |
| 4 | Rueckstoss | recoil | jumps 5 m back | 8 s |
| 5 | **Fernrohrschuss** | scope shot | plants his feet, 0.5 s aim: 62 damage at up to 32 m, fast bullet | 10 s |
| 6 | **Prellschuss** | concussion slug | 14 damage, knocks the enemy 4 m back, interrupts and stuns 1 s | 16 s |
| 7 | **Sperrfeuer** | barrage | steam-mortar barrage on the ground: 4 m circle, 16 damage per second for 4 s | 20 s |
| 8 | **Nebeltopf** | smoke pot | smashes a smoke pot: halves your threat on every enemy | 25 s |

*Play pattern.* Barrage and grenade on the pack the tank gathered, fan and recoil when something
gets close, a concussion slug to stop a wind-up or to push a runner back to the tank, the scope shot
on the boss between her telegraphs; smoke when the tank loses one to you.

---

## How the bots use the new kit

| Class | Priority (first that fits) |
|---|---|
| Bollwerk | interrupt a wind-up in reach (Schottschlag) - taunt a loose enemy - jump to an ally under 40 % who is being hit (Eiserner Beistand) - steam wall when two allies are hurt or the boss winds up - anchor a loose enemy that is far away - steam shield - vent - ram |
| Feldscher | salts on a fallen ally - emergency under 35 % - bell when three are hurt - mist when two are hurt - tincture - lantern when an enemy is on her - salve on a hurt ally without one (the tank first) - acid |
| Klinge | interrupt the focus's wind-up - chop under 35 % - bloodletting on a bleed with 3+ s left - leap - cleaver throw at range - whirl - saw tooth - overpressure |
| Schuetze | concussion slug on a wind-up or a close enemy - recoil - smoke when an enemy hunts him - barrage on 3+ clustered - grenade on 2+ - fan up close - scope shot when nothing is near - steam gun |
