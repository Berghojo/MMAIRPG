# Open world gameplay (design draft)

Status: proposal, nothing in here is built yet. "Open world" means free play inside the district maps
(docs/KARTEN.md), as opposed to the instances (Undercity, reactor raid).

## Where we stand

| Exists | Missing |
| --- | --- |
| Seven large hand-built districts, linked by trains and lifts | A reason to go to six of them |
| Data-driven enemies (camps, abilities, phases, loot) | Only one faction, 4 camps, all in the Aussenbezirk |
| 4 quests, started automatically, "kill" or "collect" | Choice, variety, anything repeatable |
| XP up to level 60, Kronen, materials, gear | Kronen and materials cannot be spent; gear only adds a damage factor, unrelated to the equippable items |
| Townsfolk with schedules and guards, walking machine, steam boost | None of them matter for play |
| | Saving: progress is lost when the game closes |

## Goal

A session of 20 to 40 minutes, alone with bots, that ends with something kept.

    pick a district -> take contracts -> travel, find things on the way -> fight -> reward
    -> spend it in the workshop -> a harder district, a higher keystone, the raid

## Pillars

1. **Contracts (the thing to do).** A board in each district offers 3 contracts; finishing one draws a new one.
   They replace the fixed quest chain as the repeatable source, the Rostbuben chain stays as the story line.
   - *Hunt*: kill n of an enemy (exists).
   - *Salvage*: collect drops (exists).
   - *Wanted*: a named elite with one extra ability, somewhere in the district.
   - *Defend*: hold a steam pump against 3 waves.
   - *Escort*: bring a porter automaton with a load across the district.
   - *Courier*: timed run; rooftops and steam boost are the short cut.
2. **Camps (where the fights are).** Hand-placed, respawning, one faction per district. A cleared camp stays
   cleared for a while and shows as such on the map.
3. **Street events (surprise).** Every few minutes something starts near the player: a burst steam main
   (close 3 valves while scavengers come), a raid on a market (townsfolk flee, guards help), a supply wagon to
   ambush. Shown on the minimap, gone if ignored.
4. **District unrest (the arc).** Contracts and events lower a district's unrest from 100 to 0. At 0 the faction
   leader appears as a district boss. Beating them calms the district, unlocks the next one and a new shop tier.
5. **Exploration (the reason to look up).** Aether shards on roofs, towers and skybridges, reached with jump and
   steam boost. Each district has a fixed, hand-placed set; sets give permanent bonuses (steam capacity, energy).
6. **World boss.** The walking machine stops being scenery: an occasional event where its legs are broken one by
   one before the boiler can be reached.

## Rewards

- **Kronen** buy gear and cosmetics at district vendors.
- **Materials** upgrade an owned piece at a workshop (3 to 5 steps).
- **Gear** becomes real equippable items with `ItemStats` and a visible look, replacing the hidden damage
  factor. The class sets (copper, night steel, royal gold) are the long-term targets.
- **Levels** unlock districts by recommendation, not by a wall.
- **Saved**: level, XP, Kronen, items, equipment, contracts, unrest, shards.

## Districts

| District | Level | Role | Faction (working title) |
| --- | --- | --- | --- |
| Innenstadt | any | Safe hub: vendors, workshop, board | none |
| Aussenbezirk | 1-10 | Start, open fields | Rostbuben (exists) |
| Hafenviertel | 10-18 | Cargo, ambushes on wagons | Smugglers |
| Industriebezirk | 18-26 | Pumps to defend, way into the Undercity | Foundry strikers |
| Die Tiefe | 26-34 | Narrow, vertical | Canal rats |
| Wissenschaftsbezirk | 34-42 | Runaway machines, turrets | Rogue automatons |
| Atoxic | 42+ | Hardest, way to the reactor raid | Reactor cult |

## Build order

Each step is playable on its own.

1. **Keep and spend:** save file, one vendor, one workshop, loot turned into real items.
2. **Contracts:** board, Hunt / Salvage / Wanted / Defend, map markers, more camps in the Aussenbezirk.
3. **Events and unrest:** two street events, the unrest meter, the Schrottbaron as first district boss.
4. **Exploration:** shards and their bonuses in the Aussenbezirk and Innenstadt.
5. **Second district:** Hafenviertel with its faction, which shows that a district is now mostly content.
6. Later: Escort, Courier, the walking machine, the remaining districts.

## Technical notes

- Rules live in `game/sim` and `game/content` (no GL), driven by `mm::Rng` and sim time, so they stay testable
  and can later run on the server. The client only draws markers and panels.
- Contracts, events and unrest are data (`assets/world/<district>.json`), loaded strictly like the enemy files.
- New faction models follow the Blender workflow in CLAUDE.md and are the most expensive part per district.
  Steps 1 to 4 need only a few hand-made props (board, valve, pump, shard).

## Open decisions

1. Who is this for first: solo with bots (assumed here), or shared world with other players?
2. Is step 1 (save, shop, items) the right start, or should there be more to do before there is more to keep?
3. Does unrest come back over time (districts stay replayable) or stay at 0 (a campaign that ends)?
