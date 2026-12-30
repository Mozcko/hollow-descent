# src/game/enemies — the creatures

`Enemy` (`Enemy.h` / `Enemy.cpp`) is the AI every creature shares: perception, chasing along the navmesh,
the attack cycle, staggers, parries, going home. Each kind of creature is a small subclass in its own file
that overrides only what makes it different:

| Hook | Default | Used by |
|---|---|---|
| `chooseAttack(context)` | melee when in reach | Echo (bolts), Echo Matron (summons, bolts, volleys), Gilded Stalker (dash), Shellback and Warden (slams) |
| `followUpChance()` | 0 % | Shellback, Warden (chain a second swing) |
| `summonsOnPhaseTwo()` | no | Echo Matron, Warden |

The creatures' numbers (health, damage, speed, windup, poise...) are in `core/Rules.h` (`EnemyStats`); their
models and animations in `app/` (`lookFor()` in `app/core/App.h`).

```mermaid
classDiagram
    class Enemy {
        +create(kind)$ unique_ptr~Enemy~
        +update(Game, index)
        #chooseAttack(AttackContext) optional~Ability~
        #followUpChance() unsigned
        #summonsOnPhaseTwo() bool
    }
    Enemy <|-- Crawler : Minion
    Enemy <|-- Skitterer : rapid claws
    Enemy <|-- Carapace : Warrior
    Enemy <|-- CrystalStalker : Rogue
    Enemy <|-- Lancer : lunging reach
    Enemy <|-- Echo : Mage
    Enemy <|-- Spitter : acid lobber
    Enemy <|-- Husk : heavy cleave
    Enemy <|-- Golem : forge slams
    Enemy <|-- Shade : dash assassin
    Enemy <|-- Shellback : boss of depth 1
    Enemy <|-- EchoMatron : boss (volleys + summons)
    Enemy <|-- GildedStalker : boss (dashes)
    Enemy <|-- AbyssalWeaver : boss of depth 3
    Enemy <|-- ForgeColossus : boss of depth 5
    Enemy <|-- Warden : boss closing every act
```

## The shared AI

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Wander: now and then
    Wander --> Idle: arrived
    Idle --> Notice: sees the hero
    Wander --> Notice: sees the hero
    Notice --> Chase: after 0.5 s (wakes its neighbours)
    Chase --> Windup: chooseAttack picks an ability
    Chase --> Retreat: a caster with the hero too close
    Retreat --> Chase: backed off
    Chase --> Return: lost the hero
    Return --> Idle: home (heals half)
    Return --> Notice: sees the hero
    Windup --> Strike: windupTime (the tell)
    Strike --> Recover: the blow is over
    Recover --> Windup: follow-up swing
    Recover --> Chase: recovered
    Chase --> Stagger: poise broken
    Windup --> Stagger: poise broken
    Stagger --> Chase
    Windup --> Parried: the hero parried
    Strike --> Parried: the hero parried
    Parried --> Chase: open to a riposte meanwhile
    Idle --> Backstabbed: the hero's backstab
    Chase --> Backstabbed: the hero's backstab
    Backstabbed --> Chase: backstabTime + backstabGetUp (held, the blow at backstabHit)
    Chase --> Dead: health 0
    Dead --> [*]
```

Bosses sleep until the hero enters their room, always see it, and at half health enter their second phase
(faster, shorter recoveries, some summon).

## Adding a creature

1. Add its `EnemyKind` in `core/Types.h` and its `EnemyStats` in `core/Rules.h`.
2. Create `enemies/<Name>.cpp` with a subclass (copy `Echo.cpp` or `Crawler.cpp`) and its `make<Name>()`;
   declare it in `Enemies.h`; add a case in `Enemy::create`; add the file to `CMakeLists.txt`.
3. Place it: give it a weight in the rosters of the floors it lives on (`rosterOfDepth` in `Rules.h`) and a cost
   in `threatOf`, or make it the boss of a depth (`bossOfDepth`). Its first floor (`debutDepth`) meets it at its own
   numbers; each floor after adds a little (`healthPerFloorSeen`, `damagePerFloorSeen`).
4. Give it a look and animations in `app/`, and tests in `tests/test_game.cpp`.

## What they learn deeper down

`AttackContext::depth` is the floor; each kind's `chooseAttack` says from which one it uses each of these.

| Attack | Who (from floor) | The answer |
|---|---|---|
| `Leap` | Crawler (2), Skitterer (3), Warden (4), Golem (7) | It lands where the hero stood at take-off: keep moving |
| `Dash` | Lancer, Shade, Stalker (3), Carapace (6) | Step aside: it locks its direction before it goes |
| `Held` | Stalker, Lancer (4), Husk, Warden (6) | Don't roll at the first twitch |
| `Spin` | Carapace, Lancer (3), Husk, Warden (7) | The ring of embers shows its reach |
| `Volley`, `Burst` | Echo (4, 5), Spitter (5) | Strafe; don't stand on a caster |
| `Blink` | Echo (5), a wounded Shade | It strikes from behind, with its whole tell |

Area attacks (`areaOf`) draw a ring of embers on the ground while they wind up.
