# Open world gameplay (design draft)

Status: the first slice of the event system is built (see "Built so far"), the rest is proposal. "Open world" means free play inside the district maps
(docs/KARTEN.md), as opposed to the instances (Undercity, reactor raid).

## Decisions so far

- The world will be **shared** between players later. Until then: solo with bots, built so it carries over.
- **Random, replayable events** are what make the districts feel alive.
- **Cities are not safe spaces.** Events happen in the streets too.
- **Non-linear side quests** run next to them.

## Where we stand

| Exists | Missing |
| --- | --- |
| Seven large hand-built districts, linked by trains and lifts | A reason to go to most of them |
| Data-driven enemies (roaming groups, abilities, phases, loot), one home faction per district | |
| Townsfolk with schedules who flee and call for help, guards who fight | |
| One quest chain per faction ("kill" or "collect"), repeatable events in every district | Choices |
| XP up to level 60, Kronen, materials, gear, saved | Vendor, workshop |
| Walking machine, steam boost | Neither matters for play |

## Loop

    walk a district -> something happens -> join in -> reward
    -> follow a lead it left behind (side quest) -> spend the reward -> go further

## Events

An **event** is a small story with a place, a start, stages and an end. A **director** per district starts them.

### Rules

- Placed on hand-picked sites (market, bridge, pump house, farmstead), picked at random; never the same event
  or site twice in a row.
- No cap on how many run at once; at least one starts within a few hundred metres of a player.
- Announced in the world first: whistle, smoke, fleeing townsfolk, shouting. The minimap marker follows.
- They run without the player. Ignoring one lets it fail, with a visible but temporary result (stall burnt,
  lamps out, a street blocked, a vendor gone for a while).
- Stages can branch: saving the wagon leads to an escort, losing it to a chase.
- Joining late is fine. Everyone who contributed (damage, healing, objective) gets their own reward.
- Enemy count and health scale with the players and bots on the spot.

### First set

| Event | Where | What happens |
| --- | --- | --- |
| Market raid | city | Scavengers hit the stalls, townsfolk flee, guards hold out; drive them off |
| Burst main | city | Steam fills a street; close 3 valves while looters move in |
| Thief on the roofs | city | Chase a courier across rooftops with the steam boost, no fight needed |
| Runaway porter | city | A porter automaton goes berserk; stop it, or repair it while it walks |
| Night of lamps | city, at night | Lamps go out street by street; escort the lamplighter |
| Supply wagon | fields | Escort it, or take it back if it is lost |
| Barn fire | fields | Carry water, free the farmers, beat the arsonists |
| Walking machine goes wild | any with a route | Rare, large: break its legs, then the boiler; needs a crowd |

Time of day and recent events weight the choice (more raids at night, looters after a burst main).

## Cities under attack

- Attackers come from somewhere believable: manholes, the canal, a train, rooftops. No spawning in plain sight.
- Townsfolk flee and guards fight (both exist). Townsfolk cannot die, they cower and get up again.
- There are no calm zones, arrival halls included. Vendors are in the streets and close their stall while an
  event is next to them.

## Side quests

Found in the world, not taken from a list: a townsperson who stops you, a note on a looted enemy, a locked
cellar, something left after an event.

- A quest is a **graph of steps**, not a chain. Several are open at once, in any order.
- Most have at least two ways through (fight, sneak over the roofs, pay, ask the right person) and two outcomes.
- Leads cross districts but never block: a dead end has another door.
- Choices change what **you** get and hear (reward, dialogue, follow-up lead), not the shared streets.

Example, "Der verschwundene Laternenanzuender": start by hearing his wife at the market, or by finding his pole
after "Night of lamps". Ask at the tavern, follow the oil trail, or question a captured scavenger. He owes the
Rostbuben money: pay, free him by force, or get him out over the roofs. Each ending opens a different lead.

The existing Rostbuben chain stays as the introduction.

## Rewards and progress

- XP, Kronen and materials from events and quests; personal loot.
- A vendor and a workshop to spend them; looted gear becomes equippable items with a look.
- **District unrest**, shared by everyone: successful events lower it, failed ones raise it. At 0 the faction
  leader appears as a district boss; afterwards it climbs again, so districts stay replayable.
- Saved per character: level, items, Kronen, quest steps.

## Built for a shared world

- The simulation decides everything (`game/sim`), clients only show it. No rule in the client.
- Events belong to the district, quests belong to the character.
- Nothing assumes one hero. Today `actors_[0]` and a single `HeroProgress` in `WorldSim` do, so progress has to
  move to each player before quests are built on top of it.
- Director randomness comes from `mm::Rng` and sim time: testable, reproducible.
- Contribution counts from the start, even while the only others are bots.

## Built so far

- `assets/events/<district>.json`, loaded strictly by `game/content/event_defs.*`. An event has sites (position,
  enemy entries, objectives or a wagon path) and stages with a goal (`defend`, `valves`, `escort`, `hunt`, `collect`, `hold`, `chase`, `jump`), a
  time limit, texts (`marker`, `action`, `counter`), enemy waves and the stage that follows on success (`next`) or failure (`fallback`).
- Director and rules in `game/sim/event_sim.cpp`: one new event every 35 to 70 s, sooner if none is near; a
  site rests for 4 minutes; enemies exist only while a player is within about 110 m; unattended events expire.
- Every district has its own set of 6 to 10 events themed on it and its home faction (53 in total), several of them comic (soup thief,
  runaway handcarts, escaped test plants, wedding cake), and one rare boss finale (`weight` below 1) with a stage before the boss.
  Enemies have no level, so every district is open from the start. Kind, site and timing are drawn anew each session.
- Client: tracker, minimap and world markers, E on valves, `--ereignis <id>` to try one.

Not yet: traces of failed events, weighting by time of day, spawning from manholes and trains (enemies emerge
at fixed entry points), steam in the streets, per-player progress (one local save file per machine for now).

## Build order

Each step is playable on its own.

1. **Events, first slice:** director, event definitions (`assets/events/<district>.json`), enemies allowed into
   the city, marker and objective display. Market raid and burst main in the Innenstadt, supply wagon in the
   Aussenbezirk. Rewards are the XP and Kronen that exist.
2. **Keep and spend:** progress per player, save file, vendor, workshop, real item drops.
3. **Side quests:** quest graph, talk prompt with choices (today E only opens doors, lifts and chests), 3 quests.
4. **More life:** more events, branching stages, traces of failed events, unrest and district boss.
5. **Districts:** one faction after another.
6. **Shared world:** transport and server on top of `combat_net`.

New faction models are likely the most expensive part per district. Until then the Rostbuben and the existing
street thugs, canal rats and automatons fill the city events.
