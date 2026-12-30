# src/app/ui — HUD and menus

| File | What it does |
|---|---|
| `UiSkin.h/.cpp` | What it is all made of: the two fonts, the stone slabs, the lozenge, the icon atlas (`icon("wpn_sword")`), and the colours (`hd::ink`). |
| `AppWidgets.cpp` | The widgets every menu uses: slabs that shrink to fit, `row`, `stepper`, `toggle`, `valueSlider`, `tabs`, text and icons. |
| `AppHud.cpp` | `drawUi` (all the 2D for the current screen), the play HUD (bars with a ghost of recent damage, creatures' bars in sight, lock-on mark, held items, relics, souls, boss bar, prompts), the minimap and big map, banners, the performance overlay. |
| `AppMenus.cpp` | Title (over a floor of its own, `openTitle` in `core/App.cpp`), prologue, class select, the choice of three as cards, pause, dialogue, codex, death, victory. |
| `AppControls.cpp` | The keys the player chooses: their rows, waiting for a new one (whoever had it takes the old), `controls.cfg`, and `withKeys` (`{Roll}` in a text becomes its key). |
| `AppSettingsMenu.cpp` | The settings' tabs, and how they reach the window, the renderers and the mixer. |
| `AppRunMenus.cpp` | Menus inside a run: bonfire (levels), inventory (with the hero turning beside it), forge, shops (soul altar and Peddler). |

The look follows "Interface" in `docs/ART_DIRECTION.md`. The files come from `assets-src/custom/ui_kit.py` (slabs and
icons) and the engine's `mge font` (Cinzel 600 and EB Garamond 500: `--size 48 --range 10` and `--range 8`).

## How a widget works

Menus use the engine's immediate-mode UI (`mge::ui`): each frame the current screen's function draws its rows and
reacts to them. The engine gives the layout, the clicks and the focus; the look is ours:

```mermaid
flowchart LR
    row["row(label, look)"] --> hit["hit(): an invisible engine button"]
    hit --> chosen{"chosen?"}
    chosen -->|yes| ember["ember slice, lozenge"]
    chosen -->|no| stone["stone slice"]
    ember --> text["icon, name, note, value"]
    stone --> text
```

- The mouse moves the focus, so there is one chosen row whatever the device.
- Sizes are for 1280 x 720; `px()` and the menu's own scale follow the window and the Interface size setting.
- Use `backPressed()`, not the engine's: Escape is already answered in `onUpdate`.
- A menu that opens in the middle of a fight ignores the buttons for 0.3 s.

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
    Dead --> ClassSelect: Descend again
    Dead --> Title
    Title --> Codex
    Pause --> Codex
    Game --> Dialogue: travellers and tablets
    Dialogue --> Game
    Victory --> Title
```

Testing a screen: `HD_SCREEN=n` jumps straight to it (0 Title ... 14 Codex, the order of `Screen` in
`core/App.h`), with `HD_WINDOW=WxH` for other sizes and `HD_CAPTURE` to save it; `HD_KEYS="Down Down Return"` presses
keys on the way.
