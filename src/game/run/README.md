# src/game/run — the run (`Game`)

`Game` owns a whole run: the hero, the current floor, its creatures, projectiles, fire, chests, pickups and
shops. It is one class split over several files by area, so no file grows too long:

| File | Area |
|---|---|
| `Game.h` | The class: the public API the view and tests use, the state, the event and data types (`Input`, `Event`, `Bolt`, `Hazard`, `Chest`, `ShopItem`...). |
| `Game.cpp` | Construction, gear changes, levelling, stamina spending, the `step` itself, lock-on targeting. |
| `GameFloor.cpp` | Starting a floor, adding creatures, the map, traps, pickups, the boss room's gates. |
| `GameCombat.cpp` | The hero's attacks, blows on the hero (parry, block, poise), damage and death of creatures, explosions, bolts, fire. |
| `GameStatus.cpp` | What creatures suffer (burning and poison over time, frost that slows, wounds that burst at the fifth) and the reactions: fire + poison blasts, fire + frost steams, a heavy shatters the frozen, a critical bursts wounds and heals. At most `reactionsPerStep` a step. |
| `GameSkills.cpp` | The weapon's skill in progress: gathering, its blows, its bolts (what each does is data in `core/Skills.h`). |
| `GameEvents.cpp` | What each room event does (`useRoomEvent`), the brood some wake, and the champion that keeps the golden chest shut (`guarded`). |
| `GameRisk.cpp` | Challenge rooms (the gates shut, waves come, a rare relic is the prize), curses until the next floor, pacts for the run. |
| `Bot.h/.cpp` | A player that plays by itself on the rules alone: `HD_DEMO` shows it, `tools/bot` plays hundreds of runs with it. |
| `GameTriggers.cpp` | The relics that are data (`core/Relics.h`): `Player::bonus` / `foeBonus` add up what they give, `trigger(On)` plays what they do (heal, afflict, shock, bolts...). |
| `GameFusions.cpp` | Two relics held together make a third (`kFusions`); what relics add to a blow. |
| `GameEnemies.cpp` | Waking nearby creatures, summons, bodies pushing apart. |
| `GameInteraction.cpp` | Capsule movement through the collision, and the interact button. |
| `GameRelics.cpp` | Relic choices (chests, shrines, bosses) and giving relics. Which relics a run can offer at all is drawn from its seed (`drawRunRelics`, `offered`). |
| `GameItems.cpp` | Consumables and the shops (soul altar, the Peddler). |

## One step

```mermaid
flowchart TD
    S(["step(input)"]) --> B["Buffer presses<br/>(none are lost during a freeze)"]
    B --> Q{"Victory, relic choice<br/>or hitstop?"}
    Q -- yes --> W(["wait: nothing moves"])
    Q -- no --> P["player.update<br/>(player/)"]
    P --> F{"New floor?"}
    F -- yes --> X(["done: the floor starts next step"])
    F -- no --> E["every enemy.update<br/>(enemies/)"]
    E --> SU["add queued summons"]
    SU --> BO["updateBolts: fly, hit, burst"]
    BO --> HZ["updateHazards: fire burns"]
    HZ --> TR["updateTraps: spikes"]
    TR --> PK["updatePickups: souls, heals, items"]
    PK --> BR["updateBossRoom: gates, boss wakes"]
    BR --> CH["updateChallenge: waves, the prize"]
    CH --> SE["separate: bodies push apart"]
```

## A blow on the hero (`hitPlayer`)

```mermaid
flowchart TD
    H(["hitPlayer(damage, from)"]) --> I{"Rolling i-frames<br/>or dead?"}
    I -- yes --> N(["ignored"])
    I -- no --> R["reduce: relics, ward, armour defence"]
    R --> PA{"Parry window open,<br/>blow from the front?"}
    PA -- yes --> PD(["enemy Parried: open to a riposte"])
    PA -- no --> BL{"Blocking,<br/>blow from the front?"}
    BL -- "yes, enough stamina" --> BS(["stamina pays, a little chip damage"])
    BL -- "yes, too little" --> GB["guard break: the rest goes through"]
    BL -- no --> HU["health loses the damage"]
    GB --> D
    HU --> D{"Health at 0?"}
    D -- "Second Wind left" --> SW(["back at 1 health"])
    D -- yes --> DE(["dead: the run ends"])
    D -- no --> PO{"Poise holds?"}
    PO -- yes --> KE(["keeps acting"])
    PO -- no --> FL(["flinches: Hit action"])
```

## Talking to the view: events

The rules never play sounds or show text. Whatever happens is pushed as an `Event` (`EventKind` plus a
position and a number) into `events()`; the view reads them after each step (`app/core/AppEvents.cpp`) and
clears them. To add feedback for something new: add an `EventKind`, push it here, handle it there.
