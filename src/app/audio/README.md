# src/app/audio — music and voices

- `Music.h/.cpp` composes the music in code for the engine's tracker synth: patterns of notes on a step grid,
  put together into songs.
- `Voice.h/.cpp` provides Animal Crossing-style procedural voice blips (`TypewriterSpeech` with 6 `VoiceProfile`s:
  `Narrator`, `Peddler`, `Krag`, `Lyra`, `Custodian`, `Tablet`) played on `mge::AudioBus::Voice` as dialogue
  and prologue text reveals character-by-character.

```mermaid
flowchart LR
    ACT["stratum (act)"] --> T["transposeFor: deeper plays lower"]
    T --> EX["explore(act)"]
    T --> BO["boss(act)"]
    EX --> UM["updateMusic (core/App.cpp)<br/>picks the song and crossfades"]
    BO --> UM
    UM --> R["title and menus: the first stratum's song<br/>boss fight: boss song; boss dead or hero dead: silence"]
```

Sound effects are not here: recorded takes come from `assets-src/custom/sfx_kit.py` (`assets/game/sfx/`)
and synth presets are set up in `makeSounds` (`core/App.cpp`); which sound plays for what is in
`core/AppEvents.cpp`.
