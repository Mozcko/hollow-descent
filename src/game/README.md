# src/game — the rules

Everything that decides what happens in a run, with no graphics. `Game` advances the whole world one step
at a time (`Game::kStep` = 1/60 s); the view only reads it and sends it an `Input`.

| Folder | Holds |
|---|---|
| [`core/`](core/README.md) | Shared vocabulary and numbers: enums (`Types.h`), every tunable number (`Rules.h`), in-game text (`Lore.h`), small math helpers (`GameMath.h`). |
| [`run/`](run/README.md) | `Game`, the run: owns everything below and runs the step. Split by area in `Game*.cpp`. |
| [`player/`](player/README.md) | `Player`, the hero: stats, gear, inventory, and its action state machine. |
| [`enemies/`](enemies/README.md) | `Enemy`, the AI every creature shares, and one subclass per creature. |
| [`world/`](world/README.md) | `Dungeon`, one floor: generation, collision, navmesh, line of sight. |
| [`meta/`](meta/README.md) | `Progress`, what carries between runs (unlocks only, never power). |

## How the pieces fit

```mermaid
classDiagram
    direction LR
    class Game {
        +step(Input)
        +player() Player
        +enemies() EnemyList
        +dungeon() Dungeon
        +events() Event[]
    }
    class Player {
        +update(Game, Input)
        health, stamina, souls
        weapons, armour, relics
    }
    class Enemy {
        +update(Game, index)
        #chooseAttack()
        #followUpChance()
        #summonsOnPhaseTwo()
    }
    class Dungeon {
        +generate(seed, depth)$
        rooms, pieces, collider, navmesh
    }
    class Rules {
        PlayerRules player
        EnemyStats per kind
        weapons, armour, relics...
    }
    Game *-- Player
    Game *-- "many" Enemy
    Game *-- Dungeon
    Game ..> Rules : reads
    Player ..> Game : acts through
    Enemy ..> Game : acts through
    Enemy <|-- Crawler
    Enemy <|-- Warden
    Enemy <|-- EchoMatron
```

`Player` and `Enemy` are friends of `Game`: they act on the world through it (move through the collision,
hit, cast, summon, open chests), while `Game` keeps what involves more than one of them (combat, pickups,
the boss room).

## Rules of this folder

- No GPU, audio or input code: it must build and run in the tests alone.
- Deterministic: randomness only from `mge::Pcg32` seeded by the run seed (never time or `rand()`).
- Every rule change comes with a test in `tests/`.
- Numbers belong in `core/Rules.h`, not scattered in the code.
