# src/app/audio — music, voices and the soundscape

- `Music.h/.cpp` composes the music in code for the engine's tracker synth: patterns of notes on a step grid,
  put together into songs.
- `Voice.h/.cpp` provides Animal Crossing-style procedural voice blips (`TypewriterSpeech` with 6 `VoiceProfile`s:
  `Narrator`, `Peddler`, `Krag`, `Lyra`, `Custodian`, `Tablet`) played on `mge::AudioBus::Voice` as dialogue
  and prologue text reveals character-by-character.
- `AppSoundscape.cpp` (methods of the app class) is what the place sounds like:
  - **Footsteps**: `animate` (`animation/AppAnimation.cpp`) calls `footstep` when the locomotion phase crosses a
    foot's touchdown (measured on the clips: 0 / 0.5 of the cycle for jog, strafes and sprint, 0.47 / 0.97 for the
    walk, 0.32 / 0.82 for the backpedal). `surfaceAt` reads the floor piece under the hero: stone, or the
    stratum's second tile (earth in the Galleries, planks in the Forges, crystal-set stone in the Heart), iron on
    spike traps and the trapdoor. Heavy armour (`loadFactor` over 0.4) adds mail shifting.
  - **Ambience**: `updateAmbience` loops the stratum's bed (`sfx_amb_a1..a4`, 20 s seamless), fading it out and
    the next one in between strata (silent on the title and at death), and every 4–11 s plays a distant
    one-shot of that stratum (drips, timber, hammers, steam, crystal, rubble), panned and muffled.
  - **Creatures**: `creatureSounds` gives each creature a voice of its family (beasts growl, spirits wail,
    constructs grind and groan): an alert when it notices the hero (one per pack: 0.35 s apart at least), a hurt
    when staggered, an idle breath or murmur every 6–13 s while unaware within 14 m; pitch lower for bigger
    bodies. `creatureFootfall` (called from `animate` with the gait phase) thuds for heavy creatures (heard to
    22 m) and taps for small ones (11 m); spirits glide in silence.

```mermaid
flowchart LR
    ACT["stratum (act)"] --> AMB["updateAmbience: bed + distant sounds"]
    ACT --> T["transposeFor: deeper plays lower"]
    T --> EX["explore(act)"]
    T --> BO["boss(act)"]
    EX --> UM["updateMusic (core/App.cpp)<br/>picks the song and crossfades"]
    BO --> UM
    UM --> R["title and menus: the first stratum's song<br/>boss fight: boss song; boss dead or hero dead: silence"]
```

Sound effects are not here: recorded takes come from `assets-src/custom/sfx_kit.py` (`assets/game/sfx/`)
and synth presets are set up in `makeSounds` (`core/App.cpp`); which sound plays for what is in
`core/AppEvents.cpp`.
