# src/game/world — the floor (`Dungeon`)

`Dungeon` is one floor: a grid of 4 m cells (`kCell`) with rooms and corridors, plus everything derived from
it. `Dungeon::generate(seed, depth)` always builds the same floor for the same run seed and depth.

It provides:
- **Layout**: `rooms()` (start, boss, treasure, shrine, forge, soul altar, the Peddler, ordinary), `floor(cell)`,
  `roomAt(cell)`, `toString()` (an ASCII picture for debugging).
- **What the view draws**: `pieces()` (floors, walls, gates, pillars, furniture), and what the rules place:
  the floor's creatures (its roster, by a threat budget per room), chests, weapons, breakable props, 5 floor items, spike traps, friendly NPCs
  (Archivist Lyra, Forgemaster Krag, the Peddler), carved Lore Tablets (`tablets()`, never two in a room) and things to try (`events()`, only in rooms with space to walk round them).
- **Physics**: `collider()` (boxes for capsule moves and raycasts), `navmesh()` (paths for the creatures),
  `lineOfSight(a, b)`.
- **State that changes**: the gates of the boss room and of the challenge room, one at a time (`setGatesClosed(closed, room)`), and broken props (`breakProp`).

## Generation

```mermaid
flowchart TD
    G(["generate(seed, depth)"]) --> SET["DungeonSettings::forDepth: 12 / 14 / 16 / 18 rooms<br/>by stratum, on a 17 to 21 cell grid"]
    SET --> RS["start room 2x2, boss room 4x4,<br/>then ordinary rooms that fit"]
    RS --> C1{"at least 3/4 of the rooms?"}
    C1 -- no --> RETRY(["new attempt, next sub-seed"])
    C1 -- yes --> CV["carve rooms; join each to its nearest<br/>earlier room (a tree, sometimes loops);<br/>count each room's links"]
    CV --> BOSS["join the boss room last,<br/>so it hangs off the far end"]
    BOSS --> C2{"boss at least 6 steps<br/>from the start?"}
    C2 -- no --> RETRY
    C2 -- yes --> ROLES["roles: a treasure room at a dead end;<br/>maybe a shrine, a forge, a soul altar, the Peddler"]
    ROLES --> TRAPS["spike traps in corridors and some rooms"]
    TRAPS --> PCS["buildPieces: walls, gates, pillars, furniture"]
    PCS --> CNT["placeContent: creatures, boss, chests,<br/>weapons, props, items"]
    CNT --> COL["buildCollision"]
    COL --> NAV["buildNavmesh"]
    NAV --> DONE(["the floor"])
```

The shops draw from their own random stream, so adding or tuning them never changes the rest of a floor.
Odds and sizes live in `DungeonSettings` (`Dungeon.h`) and constants like `kAltarChance`.

## Creatures and rewards

- Each room gets a **threat budget** from its size alone (2 per 3 cells, 2 to 10). `pickKind` draws from the
  floor's roster (`rosterOfDepth` in `core/Rules.h`) among the kinds that still fit (`threatOf`: a crawler costs 2,
  a golem 5); the first creature always comes, at most five. Deeper rooms therefore hold fewer, harder creatures,
  not more of them.
- `Encounters.h` decides who comes and how they stand: loose, a **pack** of the weakest, a **line** (the toughest by the
  door, a caster far behind) or an **ambush** (one in the open; the others lurk along the walls until the hero is
  `Rules::ambushMargin` inside).
- At most one elite per room, from the second stratum on (from the third, half of them carry two modifiers); a lone crawler in a few corridors from floor 2.
- Rooms with a single link are dead ends, side branches off the way through: the treasure room goes to one, and
  their wooden chests are about three times as likely.
- From floor 2, some floors have a **challenge room** (its own random stream, like the shops, so the rest of the floor is
  unchanged) and some wooden chests are **cursed**. `DungeonSettings` carries what the descent levels change: elites earlier
  and more often, two marks each, a bigger threat budget.
