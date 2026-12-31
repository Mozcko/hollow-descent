# src/game/core — vocabulary and numbers

Header-only. Everything else in `game/` and `app/` includes these.

| File | What's in it |
|---|---|
| `Types.h` | The enums that name things: `EnemyKind`, `Elite`, `PlayerClass`, `Race`, `WeaponId`, `ArmorId` / `ArmorSlot`, `Relic`, `Consumable`, `Stat`, `Rarity`, `Offer`... and the run's shape: 4 acts (strata) of 2, 2, 2 and 1 floors (`kFloorsInAct`, `actOf`, `kFinalDepth`). |
| `Relics.h` | The relics as data: one row each (name, rarity, how copies add up, up to three `RelicEffect`s) and the fusions (`kFusions`). An effect is a `Bonus` that holds under a condition (`When`), or an act (`Do`) set off by something (`On`). |
| `Skills.h` | The weapon skills (`SkillDef`): one per family and five weapons with their own; cost, blows, reach, statuses, bolts. |
| `Risk.h` | The danger the player asks for: `Curse` (cursed chests), `Pact` (shrines), the descent levels (`Descent`, `descentInfo`) and their numbers (`RiskRules`). |
| `RoomEvents.h` | The eight things to try in ordinary rooms (`RoomEvent`): their model, prompt, uses and what they say. |
| `Lessons.h` | What the first floor's tablets teach (`Lesson`), and the goal shown until it is done. |
| `Weapons.h` | The 24 weapons: each one's blows (`WeaponDef`), its family (`Moveset`: the light out of a roll and out of a run, the charge of the heavy, how soon a roll cuts in, how much its blows weigh), the status it leaves and the attributes it asks for. |
| `Rules.h` | **Every other tunable number**: statuses, armour, shields, classes, races, the hero (`PlayerRules`), each creature (`EnemyStats`), consumables, relics, prices; the floors' rosters (`rosterOfDepth`), each creature's threat (`threatOf`) and first floor (`debutDepth`), from which its small growth per floor counts. All reached through `kRules` (one constant instance). |
| `Lore.h` | In-game text: the prologue, the races' peoples, strata names, each floor's epitaph, 10 Codex entries, race- & depth-reactive multi-page dialogues for Lyra, Krag, and the Peddler, and Custodian boss-entry lines. |
| `GameMath.h` | Small helpers for the rules: angles (`wrapAngle`, `approachAngle`, `yawOf`), flat distances and `inReach` (is a point inside an attack's reach and cone). |

## How the numbers are organised

```mermaid
flowchart TD
    R["kRules (Rules)"] --> PR["player: PlayerRules<br/>speeds, stamina, roll, parry, flasks"]
    R --> ES["stats(kind): EnemyStats<br/>health, damage, speed, windup, poise"]
    R --> IT["items: ConsumableRules<br/>oil, ward, bombs, knives"]
    R --> MISC["bolts, spikes, fire, explosions"]
    W["weaponDef(id)"] --> AD["AttackDef per light combo step and heavy<br/>damage, cost, hitStart..hitEnd, reach, cone"]
    WS["weaponScaling(id)"] --> REQ["requirements and scaling per attribute"]
    A["armorDef(id)"] --> AR["defence, poise, weight"]
    C["classDef(class)"] --> CL["starting stats, weapon, armour, modifiers"]
    RC["raceDef(race)"] --> RA["health, speed, damage multipliers"]
    RI["relicInfo(relic)"] --> RL["rarity, kind (Softcap, Stack, Unique), effects"]
```

## Tuning tips

- Want the hero faster? `PlayerRules::runSpeed` (m/s). Rolls: `rollSpeed`, `rollTime`, the i-frame window
  `rollIFrameStart..rollIFrameEnd`.
- Fights too hard to read? Raise the creature's `windup` in its `EnemyStats` (the tell before each blow).
- An attack's active frames are `hitStart..hitEnd` in its `AttackDef` (seconds into the swing); the
  animation follows them.
- A new relic: a name in `Relic` (`Types.h`), a row in `kRelics` in the same order, and a model with its name
  (`assets-src/custom/relics/`), then `ui_kit.py` for the icon. The first 34 have effects written in the rules instead.
- Stacking relics: `relicScale` turns copies into an effect (Softcap: diminishing; Linear: one per copy;
  Unique: only once).
- Tests pin many of these numbers' consequences: run `./build/hd_tests` after changing them.
