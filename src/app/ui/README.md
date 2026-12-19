# src/app/ui — HUD and menus

| File | What it does |
|---|---|
| `AppHud.cpp` | `drawUi` (all the 2D for the current screen), the play HUD (bars with a ghost of recent damage, creatures' bars in sight, lock-on mark, consumable, souls, boss bar, prompts), the minimap and big map, the performance overlay, text helpers. |
| `AppMenus.cpp` | Menu helpers (panels that shrink to fit, UI scaling), title, prologue (auto-plays on first launch with typewriter voice blips), class select, relic choice, pause, settings, dialogue, codex, death, victory. |
| `AppRunMenus.cpp` | Menus inside a run: bonfire (levels), inventory (with live rotating 3D hero preview), forge, shops (soul altar and Peddler with modular gear & lore talk). |

Menus use the engine's immediate-mode UI (`mge::ui`): each frame the current screen's function draws its
buttons and reacts to them. Every size goes through `px()`, scaled by the UI size setting.

## Screens

```mermaid
stateDiagram-v2
    [*] --> Title
    Title --> Prologue: first run, or the Prologue button
    Prologue --> ClassSelect
    Title --> ClassSelect: New run
    Title --> Settings
    ClassSelect --> Game: start
    Game --> Pause: Esc / Start
    Pause --> Game
    Pause --> Settings
    Settings --> Pause
    Settings --> Title
    Pause --> Inventory
    Game --> Inventory: I / D-pad up
    Inventory --> Game
    Game --> Bonfire: rest at the bonfire
    Bonfire --> Inventory: Equipment
    Bonfire --> Game
    Game --> Relic: chest, shrine or boss
    Relic --> Game
    Game --> Forge: anvil
    Forge --> Game
    Game --> Shop: soul altar or the Peddler
    Shop --> Game
    Game --> Dead: the hero dies
    Game --> Victory: the last boss falls
    Dead --> Title
    Victory --> Title
```

Testing a screen: `HD_SCREEN=n` jumps straight to it (0 Title ... 12 Shop, the order of `Screen` in
`core/App.h`), with `HD_WINDOW=WxH` for other sizes and `HD_CAPTURE` to save it.
