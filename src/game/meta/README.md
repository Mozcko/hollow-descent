# src/game/meta — between runs (`Progress`)

Hollow Descent is a roguelike, not a roguelite: **only options carry over between runs, never power**.
The descent levels are such an option: winning on one opens the next (up to 8), each with one more harder rule
(`core/Risk.h`), and only the record is kept (`descentUnlocked`, `bestDescent`; save v5, older ones migrate).
`Progress` is that small meta save (`progress.sav`, v4 JSON with migrations from v1 and v2): runs played,
victories, the deepest floor, kills, unlocked classes and starting acts, `seenPrologue` (plays automatically on
first launch), and `codexMask` (the 10 discoverable lore Codex entries).

```mermaid
flowchart LR
    B1(["beat Act I's last boss"]) --> BA["Barbarian unlocked,<br/>Act II as a start"]
    D5(["reach depth 5"]) --> RO["Rogue unlocked"]
    B2(["beat Act II's last boss"]) --> MA["Mage unlocked,<br/>Act III as a start"]
    K(["Knight"]) --> AL["always available"]
```

The app calls `onBossDefeated` / `onDepthReached` from the rules' events and saves; `nextRunSeed()` gives each
new run its seed. Debug runs (`HD_DEMO`, `HD_CAPTURE`...) never read or write the real save.
