# src/game/player — the hero (`Player`)

`Player` holds everything about the hero: where it stands and what it is doing, health, stamina, flasks,
souls, attribute levels, the two weapon hands, armour, relics and consumables. Its derived numbers
(`maxHealth`, `moveSpeed`, `attackDamage`, `defence`, `poise`...) are computed from those plus `core/Rules.h`.

`Player::update` runs once per step: it reads the `Input`, starts new actions, regenerates stamina and
carries out the current action. Blows that reach the hero are handled in `run/GameCombat.cpp`
(`Game::hitPlayer`), and its attacks' hits in `Game::updateAttack`, because they involve the creatures.

## Actions

Only `Move` accepts new input; every other action runs for its own time and then returns to `Move`.

Starting an action from `Move` (checked in this order, the first that applies wins):

```mermaid
flowchart LR
    M(["Move: input"]) --> R{"roll?"}
    R -- "yes, stamina" --> ROLL["Roll"]
    R -- no --> L{"light?"}
    L -- "a parried enemy in front" --> RIP["Riposte"]
    L -- "behind a creature not swinging (no boss)" --> BS["Backstab"]
    L -- "holding block, can parry" --> PAR["Parry"]
    PAR -- "met its blow" --> PS["ParrySuccess<br/>(a light becomes the riposte)"]
    L -- "otherwise, stamina" --> LA["LightAttack"]
    L -- no --> H{"heavy?"}
    H -- "yes, stamina" --> HA["HeavyAttack"]
    H -- no --> F{"flask?"}
    F -- "flasks left" --> FL["Flask"]
    F -- no --> I{"item?"}
    I -- "a buff" --> UI["UseItem"]
    I -- "a bomb or knife" --> TH["Throw"]
    I -- no --> O["swap weapons, interact,<br/>or walk / block"]
```

Then each action runs for its own time and returns to `Move`. While it runs:

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Move
    Move --> Attack: light / heavy
    Attack --> Attack: next light pressed in time (combo, up to 3)
    Attack --> Roll: roll after the blow (cancel)
    Attack --> Move: the attack ends
    Roll --> Move: rollTime
    Move --> Hit: a blow breaks its poise
    Attack --> Hit: a blow breaks its poise
    Move --> GuardBreak: blocking without stamina
    Move --> Backstab: light from behind
    Backstab --> Move: backstabTime (invulnerable throughout)
    Hit --> Move: hitStunTime
    GuardBreak --> Move: guardBreakTime
    Hit --> Dead: health 0
    Dead --> [*]
```

(Two-handed heavies have super armour: blows don't interrupt them. The timings are in `PlayerRules`.)

## What the numbers come from

```mermaid
flowchart LR
    CL["class: starting stats"] --> LV["level(stat)"]
    BUY["levels bought at bonfires"] --> LV
    LV --> HP["maxHealth (Vigor)"]
    LV --> ST["maxStamina (Endurance)"]
    LV --> AF["attributeFactor (Str / Dex / Int vs the weapon)"]
    RACE["race"] --> HP
    RACE --> SPD["moveSpeed"]
    ARM["armour weight: loadFactor"] --> SPD
    ARM --> RS["rollSpeed"]
    REL["relics"] --> HP
    REL --> SPD
    REL --> DM["damageMultiplier"]
    AF --> DMG["attackDamage"]
    DM --> DMG
    FORGE["weapon level (forge)"] --> DMG
```
