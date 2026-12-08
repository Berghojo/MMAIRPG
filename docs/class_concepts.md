# Class concepts: four roles, five abilities each

Design document for the playable classes. Read with the concept art
(`docs/concept/classes_lineup_ingame.png`, `docs/concept/classes_turnaround_all.png`); the numbers live in
`game/sim/classes.cpp`, the rules in `game/sim/skills.cpp`. Skill names and hints are German UI strings
(ASCII transliteration); the English glosses here are for design discussion only.

## Ground rules

- **Left click is the basic attack** of the class (combo or rifle shots, `basicAttack`). Keys **1-5** are the skills.
- **No target is ever needed.** Every skill leaves where the player aims (the crosshair) and is one of four kinds
  (`SkillEffect`):
  - **Shot**: one or more projectiles along the aim. With a `radius` they burst on the first body (or at the end
    of their range): enemies in the burst are hurt, allies healed. Piercing shots fly on through every enemy.
  - **Lob**: thrown to the crosshair point on the ground (at most `range` away), lands after `windup` (the circle
    on the ground shows where), then bursts or leaves a zone that ticks every half second.
  - **Dash**: the caster moves along the aim with damage attached: enemies within `pathWidth` of the path are hit
    once on the way, then the arrival hit (`radius`, a cone of `halfAngle`), then allies within `allyRadius` of the
    arrival are healed / shielded / guarded. `stopAtEnemy` ends the dash in melee in front of the first enemy.
  - **BackJump**: jumps back (away from the nearest enemy) while firing a fan of shots the other way.
- **No resource.** The cooldown is the only gate. Fillers are short, control and burst 9-25 s, the emergency heal 45 s.
- **Charges.** Skills whose fantasy is "a pouch of" something or a burst of mobility store 2-3 uses (`charges`); each
  regrows on its own timer (`recharge`), `cooldown` is then only a short lockout between two uses.
- **Fluid combat.** A cast is never longer than 0.5 s; dashes root only for their own movement.
- **Same path for bots.** A bot fills the same `Intent` as the player's input: `aim` towards what the skill is for,
  `target` naming it (an ally for heals and the rescue, else the enemy).

## Aim assist (generous, never wonky)

`WorldSim::aimAssist`: an enemy counts as aimed at when it stands in front of the caster and at most
`1 m x scale + 10 % of the distance` beside the aim line, and never more than 0.45 rad (26 degrees) off it. Up close
that forgives a sloppy swing, far away only a slightly-off shot. When it finds one, shots, throws and dashes bend
onto it; when it finds nothing they go exactly where the player aimed, so nothing ever fires at an enemy the player
is not pointing at. Healing throws (`aimAtAllies`) look for party members instead and prefer the hurt ones. Party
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
pressure: he rams, hooks and blasts enemies onto himself (all he does counts triple threat) and charges to whoever
is in trouble.

| Key | Skill | Gloss | Kind | Effect | CD |
|---|---|---|---|---|---|
| 1 | Kolbenramme | piston ram | Dash 7 m | hits and taunts everything in the path, knock-back, 30 % less damage for 3 s | 2 charges / 10 s |
| 2 | Schleppanker | drag anchor | Shot 16 m | harpoon: the first enemy is dragged in and taunted for 4 s | 2 charges / 14 s |
| 3 | Druckwelle | pressure wave | Shot fan 9 m | five steam bolts: knock-back, taunt 3 s, triple threat | 7 s |
| 4 | Schottsprung | bulkhead leap | Dash 6 m | the landing stuns and interrupts everything within 3.5 m | 14 s |
| 5 | Eiserner Beistand | iron succour | Dash 14 m | charges to the ally at the crosshair: allies there get 45 shield and 25 % less damage, enemies there are taunted | 25 s |

## Feldscher - the field surgeon (healer, "Heiler")

**Fantasy.** A battlefield medic with a lantern staff and a bandolier of vials and canisters. Heals are thrown, the
lantern sprints in; the acid keeps the healer useful when nobody bleeds.

| Key | Skill | Gloss | Kind | Effect | CD |
|---|---|---|---|---|---|
| 1 | Heiltinktur | healing tincture | Shot 18 m | bursts on the first body it reaches: +34 to allies within 2.5 m, 10 to enemies | 3 charges / 3 s |
| 2 | Heilnebel | healing mist | Lob 16 m | a healing zone, 8 per second for 6 s | 18 s |
| 3 | Saeurephiole | acid vial | Shot 18 m | bursts 2.5 m: 12 damage, 5/s for 4 s, 30 % slower | 2 charges / 6 s |
| 4 | Laternensprint | lantern sprint | Dash 8 m | allies on the way and at the arrival +20 and 6/s for 5 s; enemies on the way 8 damage, 40 % slower | 12 s |
| 5 | Notventil | emergency valve | Lob 14 m | +60 and 30 shield within 5 m; fallen allies there stand up with 40 % | 45 s |

## Klinge - the alley butcher (melee damage, "Nahkampf")

**Fantasy.** A cleaver duellist who never stands still: hooks in, whirls through, throws, opens wounds and cashes
them in.

| Key | Skill | Gloss | Kind | Effect | CD |
|---|---|---|---|---|---|
| 1 | Hakensprung | hook leap | Dash 10 m, stops at the enemy | 22 damage on arrival, a hit takes 3 s off the cooldown | 2 charges / 10 s |
| 2 | Kreiselhieb | whirling cut | Dash 5 m | everything on the way and within 3 m: 16 damage, bleeds 5/s for 4 s | 6 s |
| 3 | Beilwurf | axe throw | Shot x2, 15 m | 12 each, bleed 6/s for 5 s, 40 % slower for 3 s | 2 charges / 8 s |
| 4 | Aderlass | bloodletting | Dash 6 m | dashes through: the rest of each bleed lands at once x1.5, half of the damage heals her | 12 s |
| 5 | Schlachterhieb | butcher's chop | Dash 5 m, stops at the enemy | 26, x2.5 below 35 % health, stuns 1 s (interrupt) | 9 s |

## Schuetze - the steam-rifle marksman (ranged damage, "Fernkampf")

**Fantasy.** A gunslinger in a long duster with a steam rifle, a pouch of pressure grenades and a recoil that throws
him out of trouble.

| Key | Skill | Gloss | Kind | Effect | CD |
|---|---|---|---|---|---|
| 1 | Fernrohrschuss | scoped shot | Shot 32 m, pierces | 0.45 s to shoulder (rooted), 55 to every enemy on the line | 8 s |
| 2 | Schrotfaecher | scatter fan | Shot x6, 12 m | 9 each in a fan, slight knock-back | 6 s |
| 3 | Druckgranate | pressure grenade | Lob 18 m | lands on the crosshair point after 0.8 s: 40 within 3.5 m | 2 charges / 14 s |
| 4 | Rueckstoss | recoil | BackJump 6 m | three shots the other way, 9 each, 35 % slower | 2 charges / 9 s |
| 5 | Prellschuss | concussion slug | Shot 18 m | 14, knocked back 4 m, stunned 1 s (interrupt) | 14 s |

## Bots

The first rule that fits, per role (`WorldSim::botIntent`):
- **Bollwerk:** a wind-up in leap range -> Schottsprung; an ally under 40 % being hit -> Eiserner Beistand; a loose
  enemy far away -> Schleppanker; a loose enemy or two enemies close -> Druckwelle; else Kolbenramme into the focus.
- **Feldscher:** a fallen ally or one under 30 % -> Notventil; two hurt -> Heilnebel; the lowest ally -> Heiltinktur
  (all vials below 50 %); an ally under 70 % a few metres away -> Laternensprint; nothing to heal -> Saeurephiole.
- **Klinge:** a wind-up or a low enemy -> Schlachterhieb; a long bleed -> Aderlass; gap -> Hakensprung, then Beilwurf;
  a pack or a fresh enemy close by -> Kreiselhieb.
- **Schuetze:** a wind-up -> Prellschuss; an enemy too close -> Rueckstoss (or Prellschuss); a cluster -> Druckgranate;
  in shotgun range -> Schrotfaecher; far away -> Fernrohrschuss.
