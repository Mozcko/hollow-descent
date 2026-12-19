# src/app/world — models in the world

| File | What it does |
|---|---|
| `Kit.h/.cpp` | Loads every model under `assets/game/` once, by file name (`model("wpn_sword")`); picks dungeon pieces per stratum (`actPiece`) and decorations with a fallback (`decor`). |
| `AppWorld.cpp` | Builds what the rules describe: the floor from the `Dungeon`'s pieces (floors, walls, gates, props, torches, chests, grounded bonfire, lore tablets), the 16 native abyss creatures, the hero & NPCs (`body_*` + 100% modular `armor_*` + `hair_*` + weapons/shields), occluders for culling, and the showcase (`HD_SHOWCASE`). |

```mermaid
flowchart TD
    D["Dungeon::pieces()"] --> BF["buildFloor"]
    BF --> E1["entities: walls, floors, gates, props"]
    BF --> T["torches with fire emitters"]
    BF --> EV["addEnemyView per creature<br/>(look from lookFor in core/App.h)"]
    BF --> OC["buildOccluders (for culling)"]
    H["hero: race, class, worn gear"] --> SH["spawnHero"]
    SH --> BODY["body_race_sex"]
    SH --> CL["clothes per zone,<br/>replaced by armour in that slot"]
    SH --> HAIR["hair"]
    SH --> AG["attachGear: weapon in the right hand,<br/>shield on the left forearm"]
```

Model names follow the files in `assets/game/` (see the project's `CLAUDE.md`, Art section). A new model is
picked up by name once its `.glb` is in the right folder.
